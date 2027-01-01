#include "neon_card.h"
#include "visual.h"
#include <cmath>
NeonCard::NeonCard(QString title, QWidget *parent) : QFrame(parent) {
  setMinimumHeight(112);
  setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
  content = new QVBoxLayout(this);
  content->setContentsMargins(17, 14, 17, 15);
  heading = new QLabel(title);
  heading->setWordWrap(true);
  heading->setObjectName("neonTitulo");
  content->addWidget(heading);
}
void NeonCard::setReading(const QJsonObject &data, QString key, QColor base) {
  const bool tinha = available;
  const QColor antes = accent;
  available = data[key].isDouble();
  double x = data[key].toDouble(), ratio = -1;
  if (key == "temp" || key == "cpuTemp") ratio = (x - 40) / 40;
  else if (key == "hotspot" || key == "memoryTemp") ratio = (x - 50) / 45;
  else if (key == "clock") ratio = x / 2400;
  else if (key == "memClock") ratio = x / 12000;
  else if (key == "fanRpm") ratio = x / 3500;
  else if (key == "fan" || key == "usage" || key == "cpuUsage" || key == "encoder" || key == "decoder") ratio = x / 100;
  if (!available) accent = visual().fr;
  else if (ratio > .85) accent = QColor(visual().escuro ? "#ff6b7f" : "#c8102e");
  else if (ratio > .65) accent = QColor(visual().escuro ? "#ffad42" : "#b35c00");
  else accent = base;
  if (historico && available) {
    leituras << x;
    while (leituras.size() > 90) leituras.removeFirst();
    teto = data[key + "Total"].isDouble() ? data[key + "Total"].toDouble() : key == "usage" || key == "temp" ? 100 : 0;
    update();
  }
  if (tinha == available && antes == accent && !toolTip().isEmpty()) return;
  setToolTip(available ? "Cor indica a faixa da leitura; clocks e RPM altos não representam falha."
                      : "Sensor não exposto pelo driver; nenhuma temperatura é estimada.");
  update();
}
namespace {
constexpr int kFaixa = 10; // largura da borda que a luz ocupa; só ela é redesenhada a cada quadro
QList<NeonCard *> visiveis;
QElapsedTimer relogio;
double anguloAtual = 0;

struct Chave {
  QSize tamanho;
  qreal dpr;
  QRgb cor;
  bool disponivel, gurim;
  bool operator==(const Chave &) const = default;
};
struct Luz { Chave chave; double angulo; QPixmap imagem; };
struct Fixo { QSize tamanho; qreal dpr; bool gurim; QPixmap fundo; QImage mascara; };
QList<Luz> luzes;   // o mesmo quadro serve para todos os cartões de igual tamanho e cor
QList<Fixo> fixos;  // fundo do cartão e forma da luz, desenhados uma vez por tamanho

const Fixo &fixo(QSize tamanho, qreal dpr, bool gurim) {
  for (const auto &f : fixos)
    if (f.tamanho == tamanho && f.dpr == dpr && f.gurim == gurim) return f;
  if (fixos.size() >= 24) fixos.removeFirst();
  Fixo f{tamanho, dpr, gurim, QPixmap(tamanho * dpr), QImage(tamanho * dpr, QImage::Format_ARGB32_Premultiplied)};
  const QRectF box = QRectF(QPointF(), QSizeF(tamanho)).adjusted(3, 3, -3, -3);
  f.fundo.setDevicePixelRatio(dpr);
  f.fundo.fill(Qt::transparent);  // o fundo da janela, liso ou de vidro, aparece em volta do cartão
  QPainter p(&f.fundo);
  p.setRenderHint(QPainter::Antialiasing);
  p.setPen(QPen(visual().l2, 1));
  p.setBrush(visual().c1);
  p.drawRoundedRect(box, 10, 10);
  p.end();
  f.mascara.setDevicePixelRatio(dpr);
  f.mascara.fill(Qt::transparent);
  QPainter m(&f.mascara);
  m.setRenderHint(QPainter::Antialiasing);
  for (int i = 6; i >= 1; --i) {
    m.setOpacity(.07); m.setPen(QPen(Qt::white, i + 3));
    m.drawRoundedRect(box, 10, 10);
  }
  m.setOpacity(1); m.setPen(QPen(Qt::white, 1.8));
  m.drawRoundedRect(box, 10, 10);
  m.end();
  fixos.append(f);
  return fixos.last();
}

QRegion borda(QSize t) {
  return QRegion(QRect(QPoint(), t)) - QRect(kFaixa, kFaixa, t.width() - 2 * kFaixa, t.height() - 2 * kFaixa);
}

QPixmap luz(const Chave &c, const Fixo &f, double angulo) {
  for (auto it = luzes.begin(); it != luzes.end(); ++it)
    if (it->chave == c) {
      if (it->angulo == angulo) return it->imagem;
      luzes.erase(it);
      break;
    }
  QImage img(f.mascara.size(), QImage::Format_ARGB32_Premultiplied);
  img.setDevicePixelRatio(c.dpr);
  img.fill(Qt::transparent);
  QConicalGradient glow(QRectF(QPointF(), QSizeF(c.tamanho)).center(), angulo);
  QColor dark = QColor::fromRgb(c.cor), light = dark;
  dark.setAlpha(22);
  light.setAlpha(c.disponivel ? 230 : 90);
  glow.setColorAt(0, dark); glow.setColorAt(.16, dark);
  glow.setColorAt(.25, light); glow.setColorAt(.31, dark);
  glow.setColorAt(.66, dark); glow.setColorAt(.75, light);
  glow.setColorAt(.81, dark); glow.setColorAt(1, dark);
  QPainter p(&img);
  p.setClipRegion(borda(c.tamanho));
  p.fillRect(QRect(QPoint(), c.tamanho), glow);
  p.setCompositionMode(QPainter::CompositionMode_DestinationIn);
  p.drawImage(0, 0, f.mascara);
  p.end();
  if (luzes.size() >= 24) luzes.removeFirst();
  luzes.append({c, angulo, QPixmap::fromImage(img)});
  return luzes.last().imagem;
}
} // namespace

void NeonCard::avancar() {
  if (visiveis.isEmpty() || !qApp->property("gpuProNeonMotion").toBool()) return;
  if (!relogio.isValid()) relogio.start();
  anguloAtual = std::fmod(relogio.elapsed() * .035, 360.);
  for (auto *card : std::as_const(visiveis)) {
    // Só os cartões grandes andam; nos pequenos a luz fica parada e custa nada
    if (card->compacto) continue;
    // Parada fora de foco ou minimizada: não disputa a GPU nem a CPU com o jogo aberto
    if (!card->window()->isActiveWindow() || card->window()->isMinimized() || card->visibleRegion().isEmpty()) continue;
    card->update(borda(card->size()));
  }
}
void NeonCard::showEvent(QShowEvent *e) { if (!visiveis.contains(this)) visiveis.append(this); QFrame::showEvent(e); }
void NeonCard::hideEvent(QHideEvent *e) { visiveis.removeAll(this); QFrame::hideEvent(e); }
NeonCard::~NeonCard() { visiveis.removeAll(this); }

void NeonCard::paintEvent(QPaintEvent *) {
  QPainter p(this);
  const bool gurim = visual().gurim;
  const Fixo f = fixo(size(), devicePixelRatioF(), gurim);
  p.drawPixmap(0, 0, f.fundo);
  if (historico && leituras.size() > 1) {
    // As últimas leituras no pé do cartão
    const QRectF a = QRectF(rect()).adjusted(5, height() - 46, -5, -5);
    const double alto = teto > 0 ? teto : qMax(1., *std::max_element(leituras.begin(), leituras.end()) * 1.25);
    QPainterPath linha;
    for (int i = 0; i < leituras.size(); ++i) {
      const QPointF pt(a.right() - (leituras.size() - 1 - i) * a.width() / 89., a.bottom() - 2 - qBound(0., leituras[i] / alto, 1.) * (a.height() - 6));
      i ? linha.lineTo(pt) : linha.moveTo(pt);
    }
    QPainterPath area = linha;
    area.lineTo(a.right(), a.bottom());
    area.lineTo(linha.elementAt(0).x, a.bottom());
    area.closeSubpath();
    QColor c = accent;
    c.setAlphaF(.16);
    p.setRenderHint(QPainter::Antialiasing);
    p.fillPath(area, c);
    p.setPen(QPen(accent, 1.6));
    p.drawPath(linha);
  }
  p.drawPixmap(0, 0, luz({size(), devicePixelRatioF(), accent.rgb(), available, gurim}, f, compacto ? 40 : anguloAtual));
}
void NeonCard::temaMudou() { fixos.clear(); luzes.clear(); }
void NeonCard::setHistory(bool on) {
  historico = on;
  content->setContentsMargins(17, 13, 17, 50);
  setMinimumHeight(138);
}

void NeonCard::setCompact(bool compact) {
  compacto = compact;
  content->setContentsMargins(compact ? 10 : 17, compact ? 8 : 14,
                              compact ? 10 : 17, compact ? 8 : 15);
  content->setSpacing(compact ? 4 : 6);
  setMinimumHeight(compact ? 64 : 112);
}
