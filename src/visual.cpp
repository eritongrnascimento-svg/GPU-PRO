#include "visual.h"
#include <cmath>
namespace {
Visual atual;
QString config(const QString &nome) {
  return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + "/" + nome;
}
using Ini = QHash<QString, QString>;
Ini lerIni(const QString &caminho) {
  Ini m;
  QFile f(caminho);
  if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) return m;
  QString grupo;
  for (const QString &bruta : QString::fromUtf8(f.readAll()).split('\n')) {
    const QString l = bruta.trimmed();
    if (l.startsWith('[')) { grupo = l; continue; }
    const int i = l.indexOf('=');
    if (i > 0 && !m.contains(grupo + l.left(i).trimmed())) m.insert(grupo + l.left(i).trimmed(), l.mid(i + 1).trimmed());
  }
  return m;
}
QColor corIni(const Ini &m, const QString &chave) {
  const QString v = m.value(chave);
  if (v.startsWith('#')) return QColor(v.left(7));
  const auto p = v.split(',');
  return p.size() >= 3 ? QColor(p[0].trimmed().toInt(), p[1].trimmed().toInt(), p[2].trimmed().toInt()) : QColor();
}
double luz(const QColor &c) {
  auto l = [](double x) { return x <= .04045 ? x / 12.92 : std::pow((x + .055) / 1.055, 2.4); };
  return .2126 * l(c.redF()) + .7152 * l(c.greenF()) + .0722 * l(c.blueF());
}
QColor com(QColor c, double a) { c.setAlphaF(a); return c; }
// Azul do Gurim ou branco; em cores médias nenhum dos dois chega a 4,5 e o preto sempre chega.
QColor sobre(const QColor &c) {
  const QColor azul("#0c1a42"), branco("#ffffff");
  const double a = contraste(azul, c), b = contraste(branco, c);
  return qMax(a, b) < 4.5 ? QColor("#000000") : a >= b ? azul : branco;
}
} // namespace

const Visual &visual() { return atual; }
double contraste(const QColor &a, const QColor &b) {
  const double x = luz(a), y = luz(b);
  return (qMax(x, y) + .05) / (qMin(x, y) + .05);
}
QColor legivel(QColor c, const QColor &fundo) {
  const double passo = luz(fundo) < .18 ? .01 : -.01;
  for (int i = 0; i < 101 && contraste(c, fundo) < 4.5; ++i)
    c = QColor::fromHslF(qMax(0.f, c.hslHueF()), c.hslSaturationF(), qBound(0., c.lightnessF() + passo, 1.));
  return c;
}
QString corCss(const QColor &c) {
  return QString("rgba(%1,%2,%3,%4)").arg(c.red()).arg(c.green()).arg(c.blue()).arg(c.alphaF(), 0, 'f', 3);
}
bool sessaoGurim() { return qEnvironmentVariable("XDG_CURRENT_DESKTOP").split(':').contains("Gurim"); }

// O lado escolhido no Gurim Desktop ou, no Plasma, no Gurim Layout.
bool botoesNaEsquerda() {
  if (sessaoGurim()) {
    QFile f(config("gurim-desktop/painel.json"));
    return f.open(QIODevice::ReadOnly) &&
           QJsonDocument::fromJson(f.readAll()).object()["compositor"].toObject()["appearance.title_bar.button_position"].toString() == "left";
  }
  return lerIni(config("kwinrc")).value("[org.kde.kdecoration2]ButtonsOnLeft").contains('X');
}
QStringList arquivosDoVisual() {
  return {config("gurim"), config("gurim-desktop"), config("gurim/apps.json"), config("gurim-desktop/painel.json"), config("kdeglobals"), config("kwinrc")};
}

void lerVisual(const QString &tema, const QColor &fabricante, bool translucida, bool desfoque) {
  Visual v;
  v.gurim = tema != "gpu";
  QFile f(config("gurim/apps.json"));
  const auto apps = f.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(f.readAll()).object() : QJsonObject();
  const Ini kde = lerIni(config("kdeglobals"));
  const QColor janela = corIni(kde, "[Colors:Window]BackgroundNormal");
  const QString esquema = kde.value("[General]ColorScheme").toLower();
  if (v.gurim) v.escuro = !(esquema.contains("claro") || esquema.contains("light") || (janela.isValid() && luz(janela) >= .18));
  if (v.gurim) {
    v.op = QColor(v.escuro ? "#0A1430" : "#f3f4f8");
    v.tx = QColor(v.escuro ? "#e8ecf6" : "#0c1a42");
    v.mn = QColor(v.escuro ? "#121d3d" : "#ffffff");
  } else {
    v.op = QColor("#0d0d12"); v.tx = QColor("#e9e9ee"); v.mn = QColor("#1b1b22");
  }
  if (v.gurim && apps["cores"].toString() == "plasma" && janela.isValid()) {
    v.op = janela;
    v.tx = legivel(corIni(kde, "[Colors:Window]ForegroundNormal"), janela);
    const int d = v.escuro ? 8 : 6;
    v.mn = QColor(qMin(255, janela.red() + d), qMin(255, janela.green() + d), qMin(255, janela.blue() + d));
  }
  QColor ac(v.escuro ? "#F6B800" : "#1F3F8F");
  if (!v.gurim) ac = fabricante;
  else if (tema == "sistema" && apps["destaque"].toString() == "sistema") {
    QColor c = corIni(kde, "[General]AccentColor");
    if (!c.isValid()) c = corIni(kde, "[Colors:Selection]BackgroundNormal");
    if (c.isValid()) ac = c;
  }
  v.ac = legivel(ac, v.escuro ? v.mn : v.op);
  v.sa = sobre(v.ac);
  const QString pedido = apps["fundo"].toString();
  if (translucida && (pedido == "vidro" || pedido == "translucido")) {
    v.fundo = pedido == "vidro" && desfoque ? "vidro" : "translucido";
    v.cobre = v.fundo == "vidro" ? .74 : .96;
  }
  v.sv = com(v.tx, v.escuro ? .80 : .84);
  v.fr = v.fundo == "solido" ? com(v.tx, v.escuro ? .64 : .72) : v.sv;
  v.c1 = v.escuro ? com(v.tx, .045) : QColor(255, 255, 255, 178);
  v.c2 = com(v.escuro ? v.tx : QColor("#1F3F8F"), v.escuro ? .10 : .12);
  v.l1 = com(v.tx, v.escuro ? .09 : .11);
  v.l2 = com(v.tx, v.escuro ? .18 : .24);
  v.campo = v.escuro ? com(v.tx, .07) : QColor(255, 255, 255, 215);
  v.er = QColor(v.escuro ? "#ff9a94" : "#b3261e");
  v.ok = QColor(v.escuro ? "#7fe7b8" : "#1d7a4f");
  atual = v;
}

// As setas das listas e dos números como imagem na cor da letra: sem uma, a folha de estilo usa o relevo do Fusion.
static QString seta(const QColor &cor, bool desce) {
  const QString pasta = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
  const QString caminho = QString("%1/seta-%2-%3.png").arg(pasta, cor.name(QColor::HexArgb).mid(1), desce ? "baixo" : "cima");
  if (!QFileInfo::exists(caminho)) {
    QDir().mkpath(pasta);
    QImage img(30, 30, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(cor, 3.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    const double d = desce ? 1 : -1;
    p.drawPolyline(QPolygonF{QPointF(6, 15 - 4.5 * d), QPointF(15, 15 + 4.5 * d), QPointF(24, 15 - 4.5 * d)});
    p.end();
    img.save(caminho);
  }
  return caminho;
}

QString folhaVisual() {
  const Visual &v = atual;
  QString s = R"(
QWidget{color:@tx;font-family:Inter,'Noto Sans',sans-serif;font-size:13px;}
QMainWindow,QStackedWidget,QScrollArea,QWidget#contentPage,QWidget#specCards{background:transparent;border:0;}
QDialog,QMessageBox{background:@op;} QMenu{background:@mn;border:1px solid @l2;padding:5px;} QMenu::item{padding:7px 22px;border-radius:5px;} QMenu::item:selected{background:@c2;}
QWidget#molduraCorpo{background:@fundo;}
QFrame#sidebar{background:@c1;border:0;border-right:1px solid @l1;}
QFrame#sidebar QScrollArea,QWidget#menuLateral{background:transparent;border:0;}
QLabel#brand{color:@tx;} QLabel#secao{color:@ac;font-size:11px;font-weight:700;padding:12px 18px 3px 20px;}
QLabel#titulo{font-size:20px;font-weight:700;} QLabel#ajuda,QLabel#rodape{color:@fr;font-size:12px;}
QLabel#versiculo{color:@fr;font-size:12px;}
QPushButton#nav{background:transparent;color:@sv;text-align:left;padding:8px 10px;margin:1px 10px;border:0;border-radius:8px;font-weight:500;}
QPushButton#nav:hover{background:@c2;color:@tx;} QPushButton#nav[active=true]{background:@c2;color:@tx;font-weight:700;}
QPushButton{background:@campo;color:@tx;font-weight:600;border:1px solid @l2;border-radius:6px;padding:7px 14px;min-height:18px;}
QPushButton:hover{background:@c2;border-color:@ac;} QPushButton:pressed{background:@l2;}
QPushButton:focus{border-color:@ac;}
QPushButton[pri=true]{background:@ac;color:@sa;border-color:@ac;} QPushButton[pri=true]:hover{background:@acv;}
QPushButton:disabled,QPushButton[pri=true]:disabled{background:transparent;color:@fr;border-color:@l1;}
QPushButton#icone{padding:6px;border-color:transparent;background:transparent;min-width:20px;} QPushButton#icone:hover{background:@c2;}
QGroupBox{background:@c1;border:1px solid @l1;border-radius:10px;margin:0;padding:40px 14px 14px 14px;font-weight:700;}
QGroupBox::title{subcontrol-origin:border;subcontrol-position:top left;left:15px;top:13px;color:@tx;}
QComboBox,QSpinBox,QDoubleSpinBox,QLineEdit{background:@campo;border:1px solid @l2;border-radius:6px;padding:5px 9px;min-height:20px;selection-background-color:@ac;selection-color:@sa;}
QComboBox:focus,QSpinBox:focus,QDoubleSpinBox:focus,QLineEdit:focus{border-color:@ac;}
QComboBox:disabled,QSpinBox:disabled,QDoubleSpinBox:disabled,QLineEdit:disabled{color:@fr;border-color:@l1;}
QComboBox QAbstractItemView{background:@mn;border:1px solid @l2;selection-background-color:@ac;selection-color:@sa;outline:0;padding:4px;}
QComboBox::drop-down{border:0;width:26px;} QComboBox::down-arrow{image:url("@setabaixo");width:10px;height:10px;}
QSpinBox::up-button,QDoubleSpinBox::up-button{border:0;width:22px;subcontrol-position:top right;} QSpinBox::down-button,QDoubleSpinBox::down-button{border:0;width:22px;subcontrol-position:bottom right;}
QSpinBox::up-arrow,QDoubleSpinBox::up-arrow{image:url("@setacima");width:9px;height:9px;} QSpinBox::down-arrow,QDoubleSpinBox::down-arrow{image:url("@setabaixo");width:9px;height:9px;}
QLabel#cena{background:@c1;border:1px solid @l1;border-radius:8px;color:@fr;}
QPlainTextEdit,QListWidget,QTableWidget{background:@c1;border:1px solid @l1;border-radius:8px;gridline-color:@l1;selection-background-color:@ac;selection-color:@sa;}
QTableCornerButton::section,QHeaderView{background:transparent;border:0;} QHeaderView::section{background:transparent;color:@fr;border:0;border-bottom:1px solid @l2;padding:7px;font-weight:600;}
QProgressBar{background:@c1;border:1px solid @l1;border-radius:6px;text-align:center;min-height:20px;} QProgressBar::chunk{background:@a2;border-radius:5px;}
QScrollBar:vertical{background:transparent;width:10px;margin:2px;} QScrollBar::handle:vertical{background:@l2;min-height:32px;border-radius:3px;} QScrollBar::handle:vertical:hover{background:@ac;}
QScrollBar:horizontal{background:transparent;height:10px;margin:2px;} QScrollBar::handle:horizontal{background:@l2;min-width:32px;border-radius:3px;}
QScrollBar::add-line,QScrollBar::sub-line{width:0;height:0;} QScrollBar::add-page,QScrollBar::sub-page{background:transparent;}
QSlider::groove:horizontal{background:@l2;height:6px;border-radius:3px;} QSlider::sub-page:horizontal{background:@ac;border-radius:3px;} QSlider::handle:horizontal{background:#ffffff;border:1px solid @l2;width:16px;margin:-6px 0;border-radius:8px;}
QSlider::sub-page:horizontal:disabled{background:@l2;}
QTabWidget::pane{border:0;border-top:1px solid @l1;} QTabBar{background:transparent;} QTabWidget::tab-bar{left:20px;}
QTabBar::tab{background:transparent;color:@sv;padding:9px 14px;border:0;border-bottom:2px solid transparent;} QTabBar::tab:hover{color:@tx;background:@c1;} QTabBar::tab:selected{color:@tx;font-weight:700;border-bottom:2px solid @ac;}
QCheckBox{spacing:9px;background:transparent;} QCheckBox:disabled{color:@fr;}
QLabel{background:transparent;} QLabel#neonTitulo{color:@fr;font-size:12px;}
QToolTip{background:@mn;color:@tx;border:1px solid @l2;padding:5px;}
)";
  s.replace("@setabaixo", seta(v.sv, true)).replace("@setacima", seta(v.sv, false));
  QColor viva = v.ac.lighter(108), a2 = v.ac;
  a2.setAlphaF(.38);
  QColor fundo = v.op;
  fundo.setAlphaF(v.cobre);
  const QList<QPair<QString, QColor>> t{{"@campo", v.campo}, {"@fundo", fundo}, {"@acv", viva}, {"@ac", v.ac}, {"@a2", a2}, {"@op", v.op}, {"@tx", v.tx},
                                        {"@sv", v.sv}, {"@fr", v.fr}, {"@c1", v.c1}, {"@c2", v.c2}, {"@l1", v.l1}, {"@l2", v.l2}, {"@sa", v.sa}, {"@mn", v.mn}};
  for (const auto &[nome, cor] : t) s.replace(nome, corCss(cor));
  return s;
}

QIcon icone(const QString &nome, const QColor &cor) {
  // Traços numa grade de 24: M mover, L linha, O círculo (x y r), R retângulo (x y l a raio), A arco (x y r início ângulo)
  static const QHash<QString, QString> desenhos{
      {"gpu", "R 3 6 18 11 2 O 9 11.5 2.6 O 16 11.5 2.6 M 6 17 L 6 20 M 11 17 L 11 20"},
      {"cpu", "R 6 6 12 12 2 R 10 10 4 4 1 M 9 6 L 9 3 M 15 6 L 15 3 M 9 21 L 9 18 M 15 21 L 15 18 M 6 9 L 3 9 M 6 15 L 3 15 M 21 9 L 18 9 M 21 15 L 18 15"},
      {"hud", "R 3 4 18 14 2 M 7 9 L 11 9 M 7 13 L 14 13 M 9 21 L 15 21"},
      {"jogo", "R 3 7 18 10 5 M 8 10 L 8 14 M 6 12 L 10 12 O 15.5 11 .7 O 17.5 13.5 .7"},
      {"overclock", "A 12 14 9 0 180 M 12 14 L 16 9 O 12 14 1.2 M 3 14 L 5 14 M 19 14 L 21 14"},
      {"tela", "R 3 4 18 12 2 M 12 16 L 12 20 M 8 20 L 16 20"},
      {"teste", "M 4 20 L 20 20 M 6 20 L 6 13 M 11 20 L 11 5 M 16 20 L 16 9"},
      {"diagnostico", "M 3 12 L 7 12 L 10 5 L 14 19 L 17 12 L 21 12"},
      {"sino", "A 12 11 6 0 180 M 6 11 L 6 16 L 4 18 L 20 18 L 18 16 L 18 11 M 10.5 21 L 13.5 21"},
      {"driver", "M 12 3 L 12 14 M 7.5 10 L 12 14.5 L 16.5 10 M 4 16 L 4 20 L 20 20 L 20 16"},
      {"ajustes", "M 4 7 L 20 7 M 4 17 L 20 17 O 9 7 2.3 O 15 17 2.3"},
      {"sobre", "O 12 12 9 M 12 11 L 12 16.5 O 12 7.8 .5"},
      {"atualizar", "A 12 12 7.5 40 280 M 18 3 L 18 7.5 L 13.5 7.5"}};
  QPixmap pm(54, 54);
  pm.setDevicePixelRatio(3);
  pm.fill(Qt::transparent);
  QPainter p(&pm);
  p.setRenderHint(QPainter::Antialiasing);
  p.scale(.75, .75);
  p.setPen(QPen(cor, 1.9, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
  const auto t = desenhos.value(nome).split(' ', Qt::SkipEmptyParts);
  QPainterPath c;
  for (int i = 0; i < t.size();) {
    const QChar k = t[i++][0];
    auto n = [&] { return i < t.size() ? t[i++].toDouble() : 0.; };
    const double x = n(), y = n();
    if (k == 'M') c.moveTo(x, y);
    else if (k == 'L') c.lineTo(x, y);
    else if (k == 'O') { const double r = n(); c.addEllipse(QPointF(x, y), r, r); }
    else if (k == 'R') { const double l = n(), a = n(), r = n(); c.addRoundedRect(x, y, l, a, r, r); }
    else if (k == 'A') { const double r = n(), a = n(), g = n(); const QRectF b(x - r, y - r, 2 * r, 2 * r); c.arcMoveTo(b, a); c.arcTo(b, a, g); }
  }
  p.drawPath(c);
  return QIcon(pm);
}

QLabel *ajuda(const QString &texto) {
  auto *l = new QLabel(texto);
  l->setObjectName("ajuda");
  l->setWordWrap(true);
  return l;
}

void arrumarBotoes(QLayout *layout) {
  if (!layout) return;
  auto botao = [](QLayoutItem *i) { return i ? qobject_cast<QPushButton *>(i->widget()) : nullptr; };
  auto *coluna = qobject_cast<QVBoxLayout *>(layout);
  for (int i = 0; i < layout->count(); ++i) {
    auto *item = layout->itemAt(i);
    if (item->layout()) { arrumarBotoes(item->layout()); continue; }
    auto *b = botao(item);
    if (!b) {
      if (item->widget() && !qobject_cast<QAbstractScrollArea *>(item->widget())) arrumarBotoes(item->widget()->layout());
      continue;
    }
    b->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
    if (!coluna) { if (qobject_cast<QFormLayout *>(layout)) layout->setAlignment(b, Qt::AlignLeft); continue; }
    // Botões empilhados viram uma fileira, enquanto couberem
    QList<QPushButton *> fila{b};
    int largura = b->fontMetrics().horizontalAdvance(b->text()) + 50;
    while (auto *seguinte = botao(layout->itemAt(i + fila.size()))) {
      largura += seguinte->fontMetrics().horizontalAdvance(seguinte->text()) + 50;
      if (largura > 860) break;
      fila << seguinte;
    }
    auto *linha = new QHBoxLayout;
    for (auto *q : std::as_const(fila)) { coluna->removeWidget(q); q->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed); linha->addWidget(q); }
    linha->addStretch();
    coluna->insertLayout(i, linha);
  }
  if (auto *linha = qobject_cast<QHBoxLayout *>(layout)) {
    bool so = linha->count() > 0;
    for (int i = 0; i < linha->count(); ++i) so = so && botao(linha->itemAt(i));
    if (so) linha->addStretch();
  }
}

int EstiloVisual::pixelMetric(PixelMetric m, const QStyleOption *o, const QWidget *w) const {
  return m == PM_IndicatorWidth || m == PM_IndicatorHeight ? 18 : QProxyStyle::pixelMetric(m, o, w);
}
void EstiloVisual::drawPrimitive(PrimitiveElement e, const QStyleOption *o, QPainter *p, const QWidget *w) const {
  const Visual &v = atual;
  if (e == PE_IndicatorCheckBox && v.ac.isValid()) {
    const bool vale = o->state & State_Enabled, sim = o->state & State_On;
    p->save();
    p->setRenderHint(QPainter::Antialiasing);
    p->setOpacity(vale ? 1 : .45);
    const QRectF r = QRectF(o->rect).adjusted(1, 1, -1, -1);
    p->setPen(QPen(sim || (o->state & State_MouseOver) ? v.ac : v.fr, 1.3));
    p->setBrush(sim ? v.ac : QColor(Qt::transparent));
    p->drawRoundedRect(r, 4.5, 4.5);
    if (sim) {
      p->setPen(QPen(v.sa, 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
      const QPointF c = r.center();
      p->drawPolyline(QPolygonF{c + QPointF(-4, 0), c + QPointF(-1.2, 3), c + QPointF(4.2, -3.2)});
    }
    p->restore();
    return;
  }
  QProxyStyle::drawPrimitive(e, o, p, w);
}
