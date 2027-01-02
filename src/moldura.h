#pragma once
#include <QMainWindow>
#include <QWidget>
// Moldura dos apps do Gurim OS: barra com os três botões no lado escolhido na sessão, cantos redondos e
// o desfoque atrás da janela. Só entra no pacote do Gurim (cmake -DGPUPRO_GURIM=ON), e respeita "usar a
// barra de título do sistema" escolhida em ~/.config/gurim/apps.json.
class Moldura : public QObject {
public:
  static bool usar();
  static bool temDesfoque();
  Moldura(QMainWindow *window, QWidget *body, QWidget *sidebar);
  QString folha() const;
  void vestir();  // refaz o lado dos botões e o desfoque depois de uma troca de aparência

protected:
  bool eventFilter(QObject *, QEvent *) override;

private:
  void ajustar();
  void desfocar();
  QMainWindow *janela;
  QWidget *barra;
  QList<QWidget *> alcas, botoes;
};
