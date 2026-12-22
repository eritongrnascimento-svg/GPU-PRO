#include "moldura.h"
#include <QtWidgets>
namespace {
constexpr int kRaio = 14; // o mesmo dos apps GTK (gurim_aparencia.RAIO)
constexpr int kBorda = 5, kCanto = 14;

class Botao : public QAbstractButton {
public:
  Botao(QColor cor, int tipo, const QString &nome, QWidget *pai) : QAbstractButton(pai), cor(cor), tipo(tipo) {
    setFixedSize(20, 20);
    setAccessibleName(nome);
    setToolTip(nome);
    setFocusPolicy(Qt::NoFocus);
    setAttribute(Qt::WA_Hover);
  }

protected:
  void paintEvent(QPaintEvent *) override {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(isDown() ? cor.darker(125) : cor);
    p.drawEllipse(QRectF(3.5, 3.5, 13, 13));
    if (!underMouse()) return;
    p.setPen(QPen(QColor(0, 0, 0, 170), 1.4, Qt::SolidLine, Qt::RoundCap));
    if (tipo == 0) {
      p.drawLine(QPointF(7.8, 7.8), QPointF(12.2, 12.2));
      p.drawLine(QPointF(12.2, 7.8), QPointF(7.8, 12.2));
    } else {
      p.drawLine(QPointF(7, 10), QPointF(13, 10));
      if (tipo == 2) p.drawLine(QPointF(10, 7), QPointF(10, 13));
    }
  }

private:
  QColor cor;
  int tipo;
};
} // namespace

bool Moldura::usar() {
#ifdef GPUPRO_GURIM
  QFile f(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + "/gurim/apps.json");
  if (f.open(QIODevice::ReadOnly) && QJsonDocument::fromJson(f.readAll()).object()["decoracao"].toString() == "sistema")
    return false;
  return true;
#else
  return false;
#endif
}

Moldura::Moldura(QMainWindow *window, QWidget *body, QWidget *sidebar) : QObject(window), janela(window) {
  janela->setWindowFlag(Qt::FramelessWindowHint);
  janela->setAttribute(Qt::WA_TranslucentBackground);
  body->setObjectName("molduraCorpo");
  body->setAttribute(Qt::WA_StyledBackground);
  sidebar->setAttribute(Qt::WA_StyledBackground);
  barra = new QWidget;
  barra->setObjectName("molduraBarra");
  barra->setAttribute(Qt::WA_StyledBackground);
  barra->setFixedHeight(40);
  auto *l = new QHBoxLayout(barra);
  l->setContentsMargins(12, 0, 12, 0);
  l->setSpacing(4);
  auto *fechar = new Botao(QColor("#ff5f57"), 0, "Fechar", barra);
  auto *minimizar = new Botao(QColor("#febc2e"), 1, "Minimizar", barra);
  auto *maximizar = new Botao(QColor("#28c840"), 2, "Maximizar", barra);
  for (auto *b : {fechar, minimizar, maximizar}) l->addWidget(b);
  l->addStretch();
  auto *titulo = new QLabel(janela->windowTitle());
  titulo->setObjectName("molduraTitulo");
  titulo->setAttribute(Qt::WA_TransparentForMouseEvents);
  connect(janela, &QWidget::windowTitleChanged, titulo, &QLabel::setText);
  l->addWidget(titulo);
  l->addStretch();
  l->addSpacing(68); // o mesmo dos botões: o título fica no meio da janela
  connect(fechar, &QAbstractButton::clicked, janela, &QWidget::close);
  connect(minimizar, &QAbstractButton::clicked, janela, &QWidget::showMinimized);
  connect(maximizar, &QAbstractButton::clicked, janela, [this] { janela->isMaximized() ? janela->showNormal() : janela->showMaximized(); });
  janela->setMenuWidget(barra);
  barra->installEventFilter(this);
  janela->installEventFilter(this);
  // Oito alças invisíveis nas bordas: sem a barra do KWin, o app é que pede para redimensionar
  const QList<Qt::Edges> bordas{Qt::TopEdge, Qt::BottomEdge, Qt::LeftEdge, Qt::RightEdge, Qt::TopEdge | Qt::LeftEdge,
                                Qt::TopEdge | Qt::RightEdge, Qt::BottomEdge | Qt::LeftEdge, Qt::BottomEdge | Qt::RightEdge};
  for (const auto e : bordas) {
    auto *a = new QWidget(janela);
    a->setObjectName("molduraAlca");
    a->setProperty("bordas", int(e));
    const bool v = e & (Qt::TopEdge | Qt::BottomEdge), h = e & (Qt::LeftEdge | Qt::RightEdge);
    const bool desce = e == (Qt::TopEdge | Qt::LeftEdge) || e == (Qt::BottomEdge | Qt::RightEdge);
    a->setCursor(v && h ? (desce ? Qt::SizeFDiagCursor : Qt::SizeBDiagCursor) : v ? Qt::SizeVerCursor : Qt::SizeHorCursor);
    a->installEventFilter(this);
    alcas << a;
  }
  ajustar();
}

QString Moldura::folha() const {
  const bool cheia = janela->isMaximized() || janela->isFullScreen();
  const int r = cheia ? 0 : kRaio;
  return QString("QMainWindow,QWidget#molduraAlca{background:transparent;}"
                 "QWidget#molduraBarra{background:#0a0a0e;border-top-left-radius:%1px;border-top-right-radius:%1px;}"
                 "QLabel#molduraTitulo{font-weight:600;}"
                 "QWidget#molduraCorpo{background:#0a0a0e;border-bottom-left-radius:%1px;border-bottom-right-radius:%1px;}"
                 "QFrame#sidebar{border-bottom-left-radius:%1px;}")
      .arg(r);
}

void Moldura::ajustar() {
  const bool cheia = janela->isMaximized() || janela->isFullScreen();
  const int w = janela->width(), h = janela->height();
  for (auto *a : alcas) {
    const auto e = Qt::Edges(a->property("bordas").toInt());
    const bool v = e & (Qt::TopEdge | Qt::BottomEdge), l = e & (Qt::LeftEdge | Qt::RightEdge);
    const int cw = v && l ? kBorda + 3 : l ? kBorda : w - 2 * kCanto, ch = v && l ? kBorda + 3 : v ? kBorda : h - 2 * kCanto;
    a->setGeometry(e & Qt::RightEdge ? w - cw : l ? 0 : kCanto, e & Qt::BottomEdge ? h - ch : v ? 0 : kCanto, cw, ch);
    a->setVisible(!cheia);
    a->raise();
  }
}

bool Moldura::eventFilter(QObject *o, QEvent *e) {
  if (o == janela) {
    if (e->type() == QEvent::Resize || e->type() == QEvent::Show) ajustar();
    if (e->type() == QEvent::WindowStateChange) {
      ajustar();
      // cantos retos com a janela cheia
      QString s = janela->styleSheet();
      static const QRegularExpression raio("(border-(?:top|bottom)-(?:left|right)-radius:)\\d+px");
      s.replace(raio, QString("\\1%1px").arg(janela->isMaximized() || janela->isFullScreen() ? 0 : kRaio));
      janela->setStyleSheet(s);
    }
    return false;
  }
  const bool esquerdo = (e->type() == QEvent::MouseButtonPress || e->type() == QEvent::MouseButtonDblClick) &&
                        static_cast<QMouseEvent *>(e)->button() == Qt::LeftButton;
  if (!esquerdo || !janela->windowHandle()) return false;
  if (o != barra) {
    janela->windowHandle()->startSystemResize(Qt::Edges(o->property("bordas").toInt()));
    return true;
  }
  if (e->type() == QEvent::MouseButtonDblClick)
    janela->isMaximized() ? janela->showNormal() : janela->showMaximized();
  else
    janela->windowHandle()->startSystemMove();
  return true;
}
