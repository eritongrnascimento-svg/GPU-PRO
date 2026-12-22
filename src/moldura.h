#pragma once
#include <QMainWindow>
#include <QWidget>
// Moldura dos apps do Gurim OS: barra com os três botões à esquerda e cantos redondos.
// Só entra no pacote do Gurim (cmake -DGPUPRO_GURIM=ON), em janelas Wayland ou X11 com transparência,
// e respeita "usar a barra de título do sistema" escolhida em ~/.config/gurim/apps.json.
class Moldura : public QObject {
public:
  static bool usar();
  Moldura(QMainWindow *window, QWidget *body, QWidget *sidebar);
  // Folha de estilo da moldura, com os tons base que applyTheme() troca pelos do Gurim.
  QString folha() const;

protected:
  bool eventFilter(QObject *, QEvent *) override;

private:
  void ajustar();
  QMainWindow *janela;
  QWidget *barra;
  QList<QWidget *> alcas;
};
