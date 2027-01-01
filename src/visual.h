#pragma once
#include <QtWidgets>
// Cores, acabamento e ícones da janela. No pacote do Gurim seguem ~/.config/gurim/apps.json, as mesmas
// escolhas dos outros aplicativos do Gurim OS (claro/escuro, destaque, opaco, translúcido ou vidro).
struct Visual {
  bool escuro = true;
  bool gurim = true;
  QString fundo = "solido";  // solido, translucido ou vidro
  double cobre = 1;          // quanto o fundo cobre, de 0 a 1
  QColor op, tx, sv, fr, c1, c2, l1, l2, ac, sa, mn, er, ok, campo;
};
const Visual &visual();
// `tema` é "gpu", "gurim" ou "sistema"; `fabricante` é a cor da marca da GPU ativa.
void lerVisual(const QString &tema, const QColor &fabricante, bool translucida, bool desfoque);
QString folhaVisual();
QString corCss(const QColor &c);
double contraste(const QColor &a, const QColor &b);
QColor legivel(QColor c, const QColor &fundo);
QIcon icone(const QString &nome, const QColor &cor);
bool sessaoGurim();
bool botoesNaEsquerda();
QStringList arquivosDoVisual();
// Botões no tamanho do texto e em fileira, em vez de esticados na largura da página.
void arrumarBotoes(QLayout *layout);
QLabel *ajuda(const QString &texto);

class EstiloVisual : public QProxyStyle {
public:
  EstiloVisual() : QProxyStyle("Fusion") { setObjectName("fusion"); }
  int pixelMetric(PixelMetric m, const QStyleOption *o, const QWidget *w) const override;
  void drawPrimitive(PrimitiveElement e, const QStyleOption *o, QPainter *p, const QWidget *w) const override;
};
