#pragma once
#include <QtWidgets>
class NeonCard : public QFrame {
  Q_OBJECT
  QVBoxLayout *content;
  QLabel *heading;
  QColor accent{"#76b900"};
  bool available = false, historico = false, compacto = false;
  QList<double> leituras;
  double teto = 0;
public:
  explicit NeonCard(QString title, QWidget *parent = nullptr);
  QVBoxLayout *body() const { return content; }
  void setCompact(bool compact);
  void setHistory(bool on);  // mostra as últimas leituras no pé do cartão
  static void temaMudou();
  void setReading(const QJsonObject &, QString key, QColor base);
  ~NeonCard() override;
  // Um quadro da luz: redesenha só a borda dos cartões à vista.
  static void avancar();
protected:
  void showEvent(QShowEvent *) override;
  void hideEvent(QHideEvent *) override;
  void paintEvent(QPaintEvent *) override;
};
