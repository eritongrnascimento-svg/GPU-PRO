#include "neon_card.h"
#include <cmath>
NeonCard::NeonCard(QString title, QWidget *parent) : QFrame(parent) {
  setAttribute(Qt::WA_OpaquePaintEvent);
  setMinimumHeight(112);
  setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
  content = new QVBoxLayout(this);
  content->setContentsMargins(17, 14, 17, 15);
  heading = new QLabel(title);
  heading->setWordWrap(true);
  heading->setStyleSheet("color:#aeb4c4;font-size:12px;background:transparent;");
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
  if (!available) accent = QColor("#596174");
  else if (ratio > .85) accent = QColor("#ff496c");
  else if (ratio > .65) accent = QColor("#ffad42");
  else accent = base;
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
  f.fundo.fill(QColor(gurim ? "#08112a" : "#101014"));
  QPainter p(&f.fundo);
  p.setRenderHint(QPainter::Antialiasing);
  p.setPen(QPen(QColor(gurim ? "#2c3f78" : "#2b3040"), 1));
  p.setBrush(QColor(gurim ? "#0f1c40" : "#13161e"));
  p.drawRoundedRect(box, 11, 11);
  p.end();
  f.mascara.setDevicePixelRatio(dpr);
  f.mascara.fill(Qt::transparent);
  QPainter m(&f.mascara);
  m.setRenderHint(QPainter::Antialiasing);
  for (int i = 6; i >= 1; --i) {
    m.setOpacity(.07); m.setPen(QPen(Qt::white, i + 3));
    m.drawRoundedRect(box, 11, 11);
  }
  m.setOpacity(1); m.setPen(QPen(Qt::white, 1.8));
  m.drawRoundedRect(box, 11, 11);
  m.end();
  fixos.append(f);
  return fixos.last();
}

QRegion borda(QSize t) {
  return QRegion(QRect(QPoint(), t)) - QRect(kFaixa, kFaixa, t.width() - 2 * kFaixa, t.height() - 2 * kFaixa);
}

QPixmap luz(const Chave &c, const Fixo &f) {
  for (auto it = luzes.begin(); it != luzes.end(); ++it)
    if (it->chave == c) {
      if (it->angulo == anguloAtual) return it->imagem;
      luzes.erase(it);
      break;
    }
  QImage img(f.mascara.size(), QImage::Format_ARGB32_Premultiplied);
  img.setDevicePixelRatio(c.dpr);
  img.fill(Qt::transparent);
  QConicalGradient glow(QRectF(QPointF(), QSizeF(c.tamanho)).center(), anguloAtual);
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
  luzes.append({c, anguloAtual, QPixmap::fromImage(img)});
  return luzes.last().imagem;
}
} // namespace

void NeonCard::avancar() {
  if (visiveis.isEmpty() || !qApp->property("gpuProNeonMotion").toBool()) return;
  if (!relogio.isValid()) relogio.start();
  anguloAtual = std::fmod(relogio.elapsed() * .035, 360.);
  for (auto *card : std::as_const(visiveis)) {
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
  const bool gurim = qApp->property("gpuProTemaGurim").toBool();
  const Fixo f = fixo(size(), devicePixelRatioF(), gurim);
  p.drawPixmap(0, 0, f.fundo);
  p.drawPixmap(0, 0, luz({size(), devicePixelRatioF(), accent.rgb(), available, gurim}, f));
}

void NeonCard::setCompact(bool compact) {
  content->setContentsMargins(compact ? 10 : 17, compact ? 8 : 14,
                              compact ? 10 : 17, compact ? 8 : 15);
  content->setSpacing(compact ? 4 : 6);
  heading->setStyleSheet(QString("color:#aeb4c4;font-size:%1px;background:transparent;").arg(compact ? 11 : 12));
  setMinimumHeight(compact ? 64 : 112);
}
