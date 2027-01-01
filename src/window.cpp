#include "app_name.h"
#include "moldura.h"
#include "visual.h"
#include "window.h"
#include "frame_feed.h"
#include "stability_chart.h"
#include "branding.h"
#include "driver_packages.h"
#include <cmath>
#include <cstdio>
#include <sys/stat.h>
#include <unistd.h>
namespace {
QLabel *label(QString s, int size = 0) {
  auto *l = new QLabel(s);
  l->setWordWrap(true);
  if (size)
    l->setStyleSheet(QString("font-size:%1px;font-weight:700;").arg(size));
  return l;
}
QPushButton *button(QString s, QBoxLayout *l = nullptr) {
  s.replace("&", "&&");
  auto *b = new QPushButton(s);
  b->setCursor(Qt::PointingHandCursor);
  if (l)
    l->addWidget(b);
  return b;
}
QGroupBox *group(QString title, QGridLayout *grid, int row, int col, int span = 1) {
  // "&" em títulos do Qt vira atalho de teclado; duplicado, aparece como texto.
  auto *g = new QGroupBox(title.replace("&", "&&"));
  if (grid)
    grid->addWidget(g, row, col, 1, span);
  return g;
}
QString quote(QString s) {
  s.replace("'", "'\\''");
  return "'" + s + "'";
}
bool writeFile(QString p, QByteArray b, QString &error) {
  QSaveFile f(p);
  if (!f.open(QIODevice::WriteOnly) || f.write(b) != b.size() || !f.commit()) {
    error = f.errorString();
    return false;
  }
  return true;
}
bool trustedHelper() { return rootHelperTrusted(installedClockHelper()); }

} // namespace
void HistoryPlot::paintEvent(QPaintEvent *) {
  QPainter p(this);
  const Visual &v = visual();
  p.setRenderHint(QPainter::Antialiasing);
  p.setPen(v.l1);
  p.setBrush(v.c1);
  p.drawRoundedRect(QRectF(rect()).adjusted(.5, .5, -.5, -.5), 8, 8);
  for (int i = 1; i < 5; ++i)
    p.drawLine(0, height() * i / 5, width(), height() * i / 5);
  p.setPen(v.fr);
  p.drawText(12, 22, samples.isEmpty() ? caption + " · aguardando dados" : caption);
  if (samples.size() < 2)
    return;
  double hi = qMax(1., *std::max_element(samples.begin(), samples.end()) * 1.2);
  QPainterPath path;
  for (int i = 0; i < samples.size(); ++i) {
    QPointF pt(10. + i * (width() - 20.) / (samples.size() - 1),
               height() - 12. - samples[i] / hi * (height() - 45));
    if (i == 0)
      path.moveTo(pt);
    else
      path.lineTo(pt);
  }
  p.setPen(QPen(palette().color(QPalette::Highlight), 2));
  p.drawPath(path);
}
QWidget *MainWindow::scrollPage(QWidget *content) {
  auto *scroll = new QScrollArea;
  scroll->setWidgetResizable(true);
  scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  content->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
  if (content->layout()) content->layout()->setSizeConstraint(QLayout::SetMinimumSize);
  scroll->setWidget(content);
  // O fundo é o da janela, pintado uma vez só: aqui não se pinta nada
  scroll->viewport()->setAutoFillBackground(false);
  content->setAutoFillBackground(false);
  return scroll;
}
QWidget *MainWindow::page(QString title) {
  auto *w = new QWidget;
  w->setObjectName("contentPage");
  auto *l = new QVBoxLayout(w);
  l->setContentsMargins(24, 16, 24, 20);
  l->setSpacing(14);
  w->setAccessibleName(title);  // o nome da página fica no cabeçalho da janela
  return w;
}
static QString temaInterface();
MainWindow::MainWindow(bool preview) : offline(preview), codecSuite(this) {
  repository = std::make_unique<Repository>(offline ? QString(":memory:")
                                                    : configRoot() + "/results.sqlite");
#ifdef GPUPRO_GURIM
  resize(1240, 780);  // paisagem, como os outros apps do Gurim
#else
  resize(1240, 900);
#endif
  setWindowIcon(Branding::windowIcon(QColor("#76b900")));
  setMinimumSize(980, 620);
  setWindowTitle(APP_NAME " · 1.0.0");
  if (!offline)
    overlayConfig = OverlayConfig::fromJson(
        QJsonDocument::fromJson(readText(configRoot() + "/overlay.json").toUtf8()).object());
  // Starting the panel never restores a previously visible HUD automatically.
  overlayConfig.enabled = false;
  auto *central = new QWidget;
  setCentralWidget(central);
  auto *main = new QHBoxLayout(central);
  main->setContentsMargins(0, 0, 0, 0);
  main->setSpacing(0);
  auto *sidebar = new QFrame;
  sidebar->setObjectName("sidebar");
  sidebar->setFixedWidth(240);
  auto *sb = new QVBoxLayout(sidebar);
  sb->setContentsMargins(0, 6, 0, 12);
  sb->setSpacing(0);
  if (!Moldura::usar()) {  // com a barra do Gurim o nome já está no alto da janela
    auto *brandRow = new QHBoxLayout;
    brandRow->setContentsMargins(20, 10, 12, 4);
    brandRow->setSpacing(10);
    auto *brandIcon = new QLabel;
    brandIcon->setPixmap(Branding::windowIcon(QColor("#76b900")).pixmap(26, 26));
    brandRow->addWidget(brandIcon);
    auto *brand = label(APP_NAME, 18);
    brand->setObjectName("brand");
    brandRow->addWidget(brand, 1);
    sb->addLayout(brandRow);
  }
  pages = new QStackedWidget;
  auto *right = new QVBoxLayout;
  right->setContentsMargins(0, 0, 0, 0);
  auto *header = new QHBoxLayout;
  header->setContentsMargins(24, 14, 24, 10);
  header->setSpacing(8);
  auto *titles = new QVBoxLayout;
  titles->setSpacing(1);
  pageTitle = new QLabel;
  pageTitle->setObjectName("titulo");
  pageHint = new QLabel;
  pageHint->setObjectName("ajuda");
  titles->addWidget(pageTitle);
  titles->addWidget(pageHint);
  header->addLayout(titles, 1);
  gpuSelect = new QComboBox;
  gpuSelect->setMinimumWidth(300);
  gpuSelect->setMaximumWidth(380);
  gpuSelect->setToolTip("Placa de vídeo mostrada e ajustada no painel");
  header->addWidget(gpuSelect);
  auto *inventoryRefresh = button("", header);
  inventoryRefresh->setObjectName("icone");
  inventoryRefresh->setProperty("icone", "atualizar");
  inventoryRefresh->setToolTip("Procurar as placas de vídeo de novo");
  inventoryRefresh->setAccessibleName("Procurar as placas de vídeo de novo");
  inventoryRefresh->setEnabled(!offline);
  connect(inventoryRefresh, &QPushButton::clicked, this, [this] {
    if (testActive || codecSuite.busy() || clockProcess.state() != QProcess::NotRunning) {
      notify("Aguarde a operação em andamento");
      return;
    }
    emit refreshInventory();
  });
  auto *notif = button("", header);
  notif->setObjectName("icone");
  notif->setProperty("icone", "sino");
  notif->setToolTip("Avisos e registros");
  notif->setAccessibleName("Avisos e registros");
  connect(notif, &QPushButton::clicked, this, [this] { pages->setCurrentIndex(7); });
  right->addLayout(header);
  right->addWidget(pages, 1);
  status = label(offline ? "PRÉVIA · dados fictícios · nenhum acesso à GPU"
                         : "Aguardando inventário de dispositivos");
  status->setObjectName("rodape");
  status->setContentsMargins(24, 6, 24, 10);
  right->addWidget(status);
  notifications = new QListWidget;
  logs = new QPlainTextEdit;
  logs->setReadOnly(true);
  logs->document()->setMaximumBlockCount(2000);
  gpuTabs = new QTabWidget;
  gpuTabs->addTab(scrollPage(dashboard()), "Agora");
  auto *specScroll = qobject_cast<QScrollArea *>(scrollPage(specs()));
  specViewport = specScroll->viewport();
  specViewport->installEventFilter(this);
  gpuTabs->addTab(specScroll, "Ficha técnica");
  pages->addWidget(gpuTabs);
  pages->addWidget(profiles());
  pages->addWidget(monitor());
  pages->addWidget(scrollPage(displays()));
  pages->addWidget(scrollPage(energy()));
  pages->addWidget(benchmarks());
  pages->addWidget(scrollPage(feedbackPage()));
  // Notificações & Logs (página 7): duas abas, como no Windows.
  auto *np = page("Avisos e registros");
  auto *nl = qobject_cast<QVBoxLayout *>(np->layout());
  centralTabs = new QTabWidget;
  auto *noticeTab = new QWidget;
  auto *noticeLayout = new QVBoxLayout(noticeTab);
  auto *clear = button("Limpar avisos", noticeLayout);
  noticeLayout->addWidget(ajuda("O que pede atenção aparece aqui e também fica nos registros."));
  noticeLayout->addWidget(notifications, 1);
  connect(clear, &QPushButton::clicked, this, [this] { notifications->clear(); log("Notificações limpas."); });
  centralTabs->addTab(noticeTab, "Avisos");
  auto *logTab = new QWidget;
  auto *ll = new QVBoxLayout(logTab);
  auto *logActions = new QHBoxLayout;
  auto *exportLogs = button("Exportar logs", logActions);
  auto *openLogs = button("Abrir pasta de logs", logActions);
  logActions->addStretch();
  ll->addLayout(logActions);
  auto *filters = new QHBoxLayout;
  logSearch = new QLineEdit;
  logSearch->setPlaceholderText("Buscar no log: ex.: gargalo, 1920×1080, overclock, falha");
  logSearch->setClearButtonEnabled(true);
  logCategory = new QComboBox;
  logCategory->addItems({"Todas", "Testes", "Gargalo", "Overclock", "HUD & FPS", "Sistema & GPU", "Perfis", "Dependências", "Avisos e erros"});
  logCount = new QLabel;
  filters->addWidget(logSearch, 1);
  filters->addWidget(logCategory);
  filters->addWidget(logCount);
  ll->addLayout(filters);
  // Busca: lista dos trechos encontrados, cada um abre o registro completo com as linhas ao redor.
  logMatchesBox = new QWidget;
  auto *matchesLayout = new QVBoxLayout(logMatchesBox);
  matchesLayout->setContentsMargins(0, 0, 0, 0);
  logMatchesTitle = new QLabel;
  matchesLayout->addWidget(logMatchesTitle);
  auto *matchesRow = new QHBoxLayout;
  logMatches = new QListWidget;
  logMatches->setMaximumHeight(170);
  logMatches->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
  matchesRow->addWidget(logMatches, 1);
  auto *openExcerpt = new QPushButton("Abrir trecho");
  matchesRow->addWidget(openExcerpt, 0, Qt::AlignTop);
  matchesLayout->addLayout(matchesRow);
  logMatchesBox->hide();
  ll->addWidget(logMatchesBox);
  connect(openExcerpt, &QPushButton::clicked, this, [this] {
    if (auto *item = logMatches->currentItem() ? logMatches->currentItem() : logMatches->item(0)) openLogExcerpt(item->data(Qt::UserRole).toString());
  });
  connect(logMatches, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem *item) { openLogExcerpt(item->data(Qt::UserRole).toString()); });
  ll->addWidget(ajuda("Tudo o que o aplicativo fez nesta sessão. Cópia diária em " + configRoot() + "/logs."));
  ll->addWidget(logs, 1);
  connect(logSearch, &QLineEdit::textChanged, this, [this] { refreshLogView(); });
  connect(logCategory, &QComboBox::currentTextChanged, this, [this] { refreshLogView(); });
  connect(openLogs, &QPushButton::clicked, this, [] {
    QDir().mkpath(configRoot() + "/logs");
    QDesktopServices::openUrl(QUrl::fromLocalFile(configRoot() + "/logs"));
  });
  connect(exportLogs, &QPushButton::clicked, this, [this] {
    auto path =
        QFileDialog::getSaveFileName(this, "Salvar logs", QDir::homePath() + "/" APP_NAME ".log");
    if (path.isEmpty())
      return;
    QString e;
    if (!writeFile(path, logLines.join('\n').toUtf8(), e))
      notify("Falha ao exportar logs", e);
    else
      log("Logs exportados: " + path);
  });
  centralTabs->addTab(logTab, "Registros");
  nl->addWidget(centralTabs, 1);
  pages->addWidget(scrollPage(np));
  pages->addWidget(scrollPage(preferencesPage()));
  pages->addWidget(updatesPage());
  pages->addWidget(scrollPage(cpuPage()));
  pages->addWidget(scrollPage(aboutPage()));
  // Menu por assunto; cada botão guarda o índice da página que abre (os índices não mudam).
  struct Entry { int page; QString icon, name, hint; };
  const QList<QPair<QString, QList<Entry>>> menu = {
      {"Acompanhar", {{0, "gpu", "Placa de vídeo", "Sensores ao vivo e ficha técnica"},
                      {10, "cpu", "Processador", "Uso, temperatura e teste dos núcleos"},
                      {2, "hud", "HUD nos jogos", "FPS e sensores por cima do jogo"}}},
      {"Ajustar", {{1, "jogo", "Jogos e filtros 3D", "Perfis por jogo, nitidez, FSR, DLSS e limite de FPS"},
                   {4, "overclock", "Overclock", "Clocks, potência, tensão e ventoinhas"},
                   {3, "tela", "Telas", "Resolução, taxa de atualização, HDR e brilho"}}},
      {"Testar", {{5, "teste", "Benchmark", "Cenas 3D, computação, vídeo e gargalo"},
                  {6, "diagnostico", "Diagnóstico", "Verificação do sistema e relatório para enviar"}}},
      {"Aplicativo", {{9, "driver", "Drivers", "Versões do driver, GPU preferida e componentes"},
                      {7, "sino", "Avisos e registros", "O que aconteceu e o que pede atenção"},
                      {8, "ajustes", "Preferências", "Cores, animação e bandeja"},
                      {11, "sobre", "Sobre", "Projeto, licenças e apoio"}}}};
  // Em tela baixa o menu rola em vez de cortar o fim
  auto *menuHost = new QWidget;
  menuHost->setObjectName("menuLateral");
  auto *ml = new QVBoxLayout(menuHost);
  ml->setContentsMargins(0, 0, 0, 0);
  ml->setSpacing(0);
  for (const auto &[section, entries] : menu) {
    auto *s = new QLabel(section);
    s->setObjectName("secao");
    ml->addWidget(s);
    for (const auto &entry : entries) {
      auto *b = button(entry.name, ml);
      b->setObjectName("nav");
      b->setProperty("page", entry.page);
      b->setProperty("icone", entry.icon);
      b->setProperty("titulo", entry.name);
      b->setProperty("dica", entry.hint);
      b->setIconSize({18, 18});
      navigation << b;
      connect(b, &QPushButton::clicked, this, [this, i = entry.page] {
        if (i == 4 && !confirmOverclock()) return;
        pages->setCurrentIndex(i);
      });
    }
  }
  // Versículo sorteado no espaço livre da barra lateral, logo abaixo do menu (igual ao Windows).
  sidebarVerse = new QLabel;
  sidebarVerse->setWordWrap(true);
  sidebarVerse->setTextFormat(Qt::RichText);
  sidebarVerse->setObjectName("versiculo");
  sidebarVerse->setContentsMargins(20, 14, 16, 0);
  ml->addWidget(sidebarVerse);
  showVerse();
  ml->addStretch();
  auto *menuScroll = new QScrollArea;
  menuScroll->setWidgetResizable(true);
  menuScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  menuScroll->setWidget(menuHost);
  menuScroll->viewport()->setAutoFillBackground(false);
  menuHost->setAutoFillBackground(false);
  sb->addWidget(menuScroll, 1);
  main->addWidget(sidebar);
  main->addLayout(right, 1);
  if (Moldura::usar()) moldura = new Moldura(this, central, sidebar);
  connect(pages, &QStackedWidget::currentChanged, this, [this](int index) {
    for (auto *b : navigation) {
      const bool active = b->property("page").toInt() == index;
      b->setProperty("active", active);
      if (active) {
        pageTitle->setText(b->property("titulo").toString());
        pageHint->setText(b->property("dica").toString());
      }
      b->style()->unpolish(b);
      b->style()->polish(b);
    }
    paintIcons();
  });
  emit pages->currentChanged(pages->currentIndex());
  for (int i = 0; i < pages->count(); ++i) {
    auto *area = qobject_cast<QScrollArea *>(pages->widget(i));
    QList<QScrollArea *> areas = pages->widget(i)->findChildren<QScrollArea *>();
    if (area) areas << area;
    for (auto *a : std::as_const(areas)) if (a->widget()) arrumarBotoes(a->widget()->layout());
  }
  for (int i = 0; i < centralTabs->count(); ++i) arrumarBotoes(centralTabs->widget(i)->layout());
  watchAppearance();
  connect(gpuSelect, qOverload<int>(&QComboBox::currentIndexChanged), this, &MainWindow::chooseGpu);
  connect(&hud, &QProcess::readyReadStandardOutput, this, [this] {
    hudOutput += hud.readAllStandardOutput();
    while (hudOutput.contains('\n')) {
      int pos = hudOutput.indexOf('\n');
      QByteArray line = hudOutput.left(pos);
      hudOutput.remove(0, pos + 1);
      if (line == "TOGGLE") {
        hudEnabled->setChecked(!hudEnabled->isChecked());
      } else if (line.startsWith("READY ")) {
        bool ok;
        int port = line.mid(6).toInt(&ok);
        if (ok && port > 0 && port < 65536) {
          hudReady = true;
          hudFailures = 0;
          emit overlayEndpoint(port, hudToken);
          log("Overlay GTK pronto; UDP em 127.0.0.1:" + QString::number(port));
        }
      }
    }
  });
  connect(&hud, &QProcess::readyReadStandardError, this,
          [this] { log("HUD: " + QString::fromUtf8(hud.readAllStandardError()).trimmed()); });
  connect(&hud, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this,
          [this](int code, QProcess::ExitStatus) {
            emit overlayEndpoint(0, {});
            if (!closing && overlayConfig.enabled) {
              ++hudFailures;
              if (hudFailures >= 3) {
                hudEnabled->setChecked(false);
                notify("HUD indisponível após três tentativas",
                       "Verifique X11/XWayland e consulte os logs. Reative Exibir "
                       "HUD para tentar novamente.");
              } else
                notify("Overlay encerrado",
                       QString("Código %1; nova tentativa supervisionada").arg(code));
            }
          });
  supervise.setInterval(3000);
  connect(&supervise, &QTimer::timeout, this, [this] {
    if (overlayConfig.enabled && hud.state() == QProcess::NotRunning)
      startHud();
  });
  if (!offline)
    supervise.start();
  connect(&clockProcess, &QProcess::readyReadStandardOutput, this, [this] {
    clockOutput += clockProcess.readAllStandardOutput();
    while (clockOutput.contains('\n')) {
      int pos = clockOutput.indexOf('\n');
      auto line = clockOutput.left(pos);
      clockOutput.remove(0, pos + 1);
      handleClockLine(line);
    }
  });
  connect(&clockProcess, &QProcess::readyReadStandardError, this, [this] {
    log("Helper de clocks: " + QString::fromUtf8(clockProcess.readAllStandardError()));
  });
  connect(&clockProcess, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this,
          [this](int code, QProcess::ExitStatus) {
            if (trialActive) {
              if (!trialLease.contains("restored")) {
                trialLease = {{"valid", false},
                              {"restored", false},
                              {"error", "Helper encerrou sem confirmar restauração"}};
              }
              if (graphicsProcess.state() != QProcess::NotRunning) {
                graphicsProcess.kill();
              } else
                finishClockTrial();
            } else {
              setTesting(false);
              notify(code == 0 ? "Ajuste confirmado pelo driver"
                               : "Ajuste não confirmado; consulte os logs");
            }
          });
  connect(&clockProcess, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
    if (error == QProcess::FailedToStart) {
      if (trialActive) {
        trialLease = {{"valid", false},
                      {"restored", true},
                      {"error", "Não foi possível iniciar autorização"}};
        finishClockTrial();
      } else
        setTesting(false);
      notify("Não foi possível iniciar o helper", clockProcess.errorString());
    }
  });
  if (offline) {
    Gpu a;
    a.name = "NVIDIA GeForce · exemplo visual";
    a.vendor = "NVIDIA";
    a.pci = "0000:01:00.0";
    a.deviceId = "0x0000";
    a.specs = {{"Origem", "Dados fictícios para verificar layout"}};
    Gpu b = a;
    b.vendor = "AMD";
    b.name = "AMD Radeon · exemplo visual";
    b.pci = "0000:02:00.0";
    Gpu c = a;
    c.vendor = "Intel";
    c.name = "Intel Arc · exemplo visual";
    c.pci = "0000:03:00.0";
    setInventory({a, b, c});
    updateSnapshot({{"name", a.name},
                    {"pci", a.pci},
                    {"usage", 42},
                    {"temp", 58},
                    {"vram", 4294967296.},
                    {"vramTotal", 12884901888.},
                    {"power", 125.4},
                    {"clock", 1800},
                    {"memClock", 7000},
                    {"encoder", 0},
                    {"decoder", 0},
                    {"fan", 35},
                    {"fps", 120.0}, {"fpsLow", 74.8}, {"fpsAvg", 112.5}, {"fpsMax", 144.0},
                    {"frameTimes", QJsonArray{8.3,8.5,8.1,9.0,8.7,12.0,8.2,8.4,9.1,8.6,8.3}}});
  } else {
    qRegisterMetaType<QList<Gpu>>();
    service = new TelemetryService;
    service->moveToThread(&telemetryThread);
    connect(&telemetryThread, &QThread::started, service, &TelemetryService::start);
    connect(&telemetryThread, &QThread::finished, service, &QObject::deleteLater);
    connect(service, &TelemetryService::inventory, this, &MainWindow::setInventory);
    connect(service, &TelemetryService::snapshot, this, &MainWindow::updateSnapshot);
    connect(this, &MainWindow::selectGpu, service, &TelemetryService::choose);
    connect(this, &MainWindow::configureOverlay, service, &TelemetryService::overlay);
    connect(this, &MainWindow::overlayEndpoint, service, &TelemetryService::endpoint);
    connect(this, &MainWindow::trackProcess, service, &TelemetryService::process);
    connect(this, &MainWindow::refreshInventory, service, &TelemetryService::refresh);
    telemetryThread.start();
  }
  connect(&codecSuite, &CodecSuite::progress, this, [this](int value, QString text) {
    panels["video"].progress->setValue(value);
    panels["video"].result->setText(text);
  });
  connect(&codecSuite, &CodecSuite::result, this, &MainWindow::finishTest);
  connect(&graphicsProcess, &QProcess::readyReadStandardOutput, this, [this] {
    graphicsOutput += graphicsProcess.readAllStandardOutput();
    while (graphicsOutput.contains('\n')) {
      int n = graphicsOutput.indexOf('\n');
      auto line = graphicsOutput.left(n);
      graphicsOutput.remove(0, n + 1);
      if (line.startsWith("PROGRESS ")) {
        graphicsWatchdog.start(15000);
        auto p = QJsonDocument::fromJson(line.mid(9)).object();
        auto &panel = panels[activeKind == "clock-trial" ? "graphics" : activeKind];
        panel.progress->setValue(p["progress"].toInt());
        panel.plot->add(p["gpuMeanMs"].toDouble());
        panel.result->setText(QString("Cena %1 · GPU %2 ms")
                                  .arg(p["scene"].toInt() + 1)
                                  .arg(p["gpuMeanMs"].toDouble(), 0, 'f', 2));
      } else if (line.startsWith("FRAME ") && graphicsFiles) {
        auto &panel = panels[activeKind == "clock-trial" ? "graphics" : activeKind];
        QPixmap frame(graphicsFiles->filePath("live.jpg"));
        if (!frame.isNull()) {
          panel.preview->setPixmap(frame.scaled(panel.preview->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
          ++liveFrameCount;
          if (!benchmarkCheckFile.isEmpty() && liveFrameCount == 30) grab().save(benchmarkCheckFile + ".live.png");
        }
      } else if (line.startsWith("RESULT "))
        graphicsResult = QJsonDocument::fromJson(line.mid(7)).object();
    }
  });
  connect(&graphicsProcess, &QProcess::readyReadStandardError, this, [this] {
    log("Renderizador: " + QString::fromUtf8(graphicsProcess.readAllStandardError()));
  });
  connect(&graphicsProcess, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this,
          [this](int code, QProcess::ExitStatus state) {
            graphicsWatchdog.stop();
            auto r = graphicsResult;
            if (r.isEmpty() || state != QProcess::NormalExit) {
              r = {{"valid", false},
                   {"error", "Processo gráfico interrompido ou sem resultado"},
                   {"errorCode", "WORKER_INTERRUPTED"}};
            }
            if (code != 0)
              r["valid"] = false;
            handleGraphics(r);
          });
  connect(&graphicsProcess, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
    if (e == QProcess::FailedToStart) {
      graphicsWatchdog.stop();
      handleGraphics({{"valid", false},
                      {"error", graphicsProcess.errorString()},
                      {"errorCode", "WORKER_UNAVAILABLE"}});
    }
  });
  graphicsWatchdog.setSingleShot(true);
  connect(&graphicsWatchdog, &QTimer::timeout, this, [this] {
    graphicsProcess.kill();
    notify("Teste interrompido por ausência de progresso");
  });
  auto *neonTimer = new QTimer(this);
  neonTimer->setTimerType(Qt::PreciseTimer);
  neonTimer->setInterval(16);
  connect(neonTimer, &QTimer::timeout, this, &NeonCard::avancar);
  neonTimer->start();
  clockProcess.setProcessEnvironment(nativeEnvironment());
  setupTray();
  applyTheme();
  // Trocou a cor de destaque nas Configurações: o app acompanha aberto
  auto *cores = new QFileSystemWatcher(this);
  const QString pasta = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
  cores->addPath(pasta + "/kdeglobals");
  connect(cores, &QFileSystemWatcher::fileChanged, this, [this, cores, pasta] {
    QTimer::singleShot(250, this, [this, cores, pasta] {
      if (!cores->files().contains(pasta + "/kdeglobals")) cores->addPath(pasta + "/kdeglobals");
      if (temaInterface() == "sistema" && QColor(themeAccent()) != brandingAccent) applyTheme();
    });
  });
  navigation[0]->setProperty("active", true);
}
MainWindow::~MainWindow() {
  closing = true;
  supervise.stop();
  hud.terminate();
  if (!hud.waitForFinished(1000)) {
    hud.kill();
    hud.waitForFinished(1000);
  }
  if (service) {
    QMetaObject::invokeMethod(service, &TelemetryService::stop, Qt::BlockingQueuedConnection);
    telemetryThread.quit();
    telemetryThread.wait();
  }
  graphicsProcess.disconnect(this);
  graphicsProcess.kill();
  graphicsProcess.waitForFinished(1500);
}
void MainWindow::closeEvent(QCloseEvent *e) {
  if (driverBusy) { notify("Aguarde o gerenciador de pacotes terminar antes de encerrar"); e->ignore(); return; }
  if (clockProcess.state() != QProcess::NotRunning) {
    notify("Aguarde a operação de energia terminar");
    e->ignore();
    return;
  }
  if (displayBusy) {
    notify("Aguarde a operação de tela terminar");
    e->ignore();
    return;
  }
  if (!explicitQuit && keepInTray && keepInTray->isChecked() && tray && tray->isVisible() && QSystemTrayIcon::isSystemTrayAvailable()) {
    hide(); e->ignore(); return;
  }
  closing = true;
  if (graphicsProcess.state() != QProcess::NotRunning)
    graphicsProcess.kill();
  codecSuite.cancel();
  QMainWindow::closeEvent(e);
}
// Categoria deduzida do texto, mesma regra da versão Windows, para o filtro do log.
QString MainWindow::logCategoryFor(const QString &text, bool notify) {
  if (notify || text.startsWith("Falha") || text.contains("ERRO")) return "Avisos e erros";
  if (text.contains("Gargalo") || text.contains("gargalo")) return "Gargalo";
  if (text.startsWith("Teste") || text.contains("benchmark", Qt::CaseInsensitive)) return "Testes";
  if (text.startsWith("Ajuste") || text.contains("Overclock") || text.contains("helper", Qt::CaseInsensitive)) return "Overclock";
  if (text.startsWith("HUD") || text.contains("Overlay") || text.contains("frametime", Qt::CaseInsensitive)) return "HUD & FPS";
  if (text.startsWith("Perfil") || text.contains("Gamescope") || text.contains("MangoHud")) return "Perfis";
  if (text.contains("pacote", Qt::CaseInsensitive) || text.contains("dependênc", Qt::CaseInsensitive) || text.contains("driver", Qt::CaseInsensitive)) return "Dependências";
  return "Sistema & GPU";
}
void MainWindow::openLogExcerpt(const QString &line) {
  const int index = logLines.indexOf(line);
  // Registros com JSON (resultados de teste) aparecem formatados.
  QString readable = line;
  if (const int at = line.indexOf(" registro: {"); at >= 0) {
    const auto doc = QJsonDocument::fromJson(line.mid(at + 11).toUtf8());
    if (!doc.isNull()) readable = line.left(at) + " registro:\n" + QString::fromUtf8(doc.toJson(QJsonDocument::Indented));
  }
  QStringList before, after;
  for (int i = qMax(0, index - 3); index >= 0 && i < index; ++i) before << logLines[i];
  for (int i = index + 1; index >= 0 && i < qMin(int(logLines.size()), index + 4); ++i) after << logLines[i];
  QDialog dialog(this);
  dialog.setWindowTitle("Trecho do log");
  dialog.resize(1000, 620);
  auto *layout = new QVBoxLayout(&dialog);
  auto *view = new QTextEdit;
  view->setReadOnly(true);
  view->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
  QString html = "<div style='color:" + legivel(QColor("#8a8a8a"), visual().op).name() + "'>" + before.join("<br>").toHtmlEscaped().replace("&lt;br&gt;", "<br>") + "</div>";
  html += "<pre style='border:1px solid " + QColor(themeAccent()).name() + ";padding:8px;white-space:pre-wrap'>" + readable.toHtmlEscaped() + "</pre>";
  html += "<div style='color:" + legivel(QColor("#8a8a8a"), visual().op).name() + "'>" + after.join("<br>").toHtmlEscaped().replace("&lt;br&gt;", "<br>") + "</div>";
  view->setHtml(html);
  layout->addWidget(view, 1);
  auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close);
  auto *copy = buttons->addButton("Copiar trecho", QDialogButtonBox::ActionRole);
  connect(copy, &QPushButton::clicked, &dialog, [readable] { QGuiApplication::clipboard()->setText(readable); });
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  layout->addWidget(buttons);
  dialog.exec();
}
void MainWindow::refreshLogView() {
  if (!logs) return;
  const QString search = logSearch ? logSearch->text().trimmed() : QString();
  const QString category = logCategory ? logCategory->currentText() : "Todas";
  QStringList rows;
  for (const auto &line : logLines)
    if ((category == "Todas" || line.contains("[" + category + "]")) &&
        (search.isEmpty() || line.contains(search, Qt::CaseInsensitive)))
      rows << line;
  logs->setPlainText(rows.isEmpty() ? (logLines.isEmpty() ? "Nenhuma operação registrada nesta sessão."
                                                          : "Nenhum registro corresponde ao filtro.")
                                    : rows.join('\n'));
  logs->moveCursor(QTextCursor::End);
  if (logCount) logCount->setText(QString("%1 de %2 registros").arg(rows.size()).arg(logLines.size()));
  if (logMatches) {
    logMatches->clear();
    const bool show = !search.isEmpty() && !rows.isEmpty();
    logMatchesBox->setVisible(show);
    if (show) {
      logMatchesTitle->setText(QString("Trechos com “%1”: %2%3 · selecione e clique em Abrir trecho (ou duplo clique)")
                                   .arg(search).arg(rows.size()).arg(rows.size() > 30 ? " · os 30 mais recentes" : ""));
      for (int i = rows.size() - 1, shown = 0; i >= 0 && shown < 30; --i, ++shown) {
        const QString &line = rows[i];
        const int at = line.indexOf(search, 0, Qt::CaseInsensitive);
        const int start = qMax(22, at - 50);
        QString preview = line.left(19) + " · " + (start > 22 ? "…" : "") + line.mid(start, 170) + (start + 170 < line.size() ? "…" : "");
        auto *item = new QListWidgetItem(preview);
        item->setData(Qt::UserRole, line);
        logMatches->addItem(item);
      }
    }
  }
  if (centralTabs) centralTabs->setTabText(1, QString("Registros (%1)").arg(logLines.size()));
}
static void recordLine(QStringList &lines, const QString &text, bool notify) {
  const auto now = QDateTime::currentDateTime();
  const QString line = now.toString("yyyy-MM-dd HH:mm:ss") + " · [" + MainWindow::logCategoryFor(text, notify) + "] · " + QString(text).replace('\n', " · ");
  lines << line;
  while (lines.size() > 2000) lines.removeFirst();
  // Cópia diária, como no Windows (%LOCALAPPDATA%\GPU-PRO\logs).
  const QString folder = configRoot() + "/logs";
  QDir().mkpath(folder);
  QFile file(folder + "/" APP_NAME "-" + now.toString("yyyy-MM-dd") + ".log");
  if (file.open(QIODevice::Append | QIODevice::Text)) file.write((line + '\n').toUtf8());
}
void MainWindow::log(QString s) {
  if (s.trimmed().isEmpty()) return;
  recordLine(logLines, s, false);
  refreshLogView();
  // Ajustes aplicados ou restaurados viram marcas no gráfico de estabilidade do Overclock.
  if (stability && logCategoryFor(s, false) == "Overclock" &&
      (s.contains("aplic", Qt::CaseInsensitive) || s.contains("restaur", Qt::CaseInsensitive) || s.contains("confirm", Qt::CaseInsensitive)))
    stability->mark(s.section('\n', 0, 0));
}
void MainWindow::notify(QString title, QString detail) {
  recordLine(logLines, title + (detail.isEmpty() ? "" : "\n" + detail), true);
  refreshLogView();
  if (notifications) {
    notifications->insertItem(0, QDateTime::currentDateTime().toString("HH:mm ") + title + "\n" +
                                     detail);
    if (notifications->count() > 200)
      delete notifications->takeItem(200);
    if (centralTabs) centralTabs->setTabText(0, QString("Avisos (%1)").arg(notifications->count()));
  }
}
// Tema da interface: "gpu" (cor do fabricante da GPU ativa), "gurim" (cobalto e amarelo) ou "sistema"
// (cobalto com a cor de destaque escolhida no Plasma).
static QString temaInterface() {
#ifdef GPUPRO_GURIM
  return QSettings().value("ui/theme", "sistema").toString();
#else
  return QSettings().value("ui/theme", "gpu").toString();
#endif
}
QString MainWindow::themeAccent() const { return visual().ac.isValid() ? visual().ac.name() : "#76b900"; }
void MainWindow::paintIcons() {
  for (auto *b : findChildren<QPushButton *>()) {
    const QString nome = b->property("icone").toString();
    if (!nome.isEmpty()) b->setIcon(icone(nome, b->property("active").toBool() ? visual().ac : visual().sv));
  }
}
void MainWindow::applyTheme() {
  const QColor vendor(selected >= 0 && selected < gpus.size() ? gpus[selected].accent() : QString("#76b900"));
  lerVisual(temaInterface(), vendor, moldura != nullptr, Moldura::temDesfoque());
  const Visual &v = visual();
  updateBranding(v.ac);
  QPalette p;
  p.setColor(QPalette::Window, v.op);
  p.setColor(QPalette::WindowText, v.tx);
  p.setColor(QPalette::Base, v.mn);
  p.setColor(QPalette::AlternateBase, v.op);
  p.setColor(QPalette::Text, v.tx);
  p.setColor(QPalette::Button, v.mn);
  p.setColor(QPalette::ButtonText, v.tx);
  p.setColor(QPalette::ToolTipBase, v.mn);
  p.setColor(QPalette::ToolTipText, v.tx);
  p.setColor(QPalette::PlaceholderText, v.fr);
  p.setColor(QPalette::Highlight, v.ac);
  p.setColor(QPalette::HighlightedText, v.sa);
  for (auto papel : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText}) p.setColor(QPalette::Disabled, papel, v.fr);
  QApplication::setPalette(p);
  QString folha = folhaVisual();
  if (moldura) folha += moldura->folha();
  setStyleSheet(folha);
  if (moldura) moldura->vestir();
  paintIcons();
  // As cores das linhas do gráfico viram letra aqui: ajustadas até dar para ler no fundo atual
  for (auto *check : findChildren<QCheckBox *>())
    if (const QColor serie(check->property("serie").toString()); serie.isValid())
      check->setStyleSheet(QString("QCheckBox{color:%1;}").arg(legivel(serie, v.escuro ? v.mn : v.op).name()));
  NeonCard::temaMudou();
  for (auto *card : findChildren<NeonCard *>()) card->update();
  showVerse();
  refreshStability();
}
// A escolha feita em outro aplicativo do Gurim, no Gurim Layout ou nas cores do sistema vale aqui na hora.
void MainWindow::watchAppearance() {
  auto *vigia = new QFileSystemWatcher(this);
  auto *espera = new QTimer(this);
  espera->setSingleShot(true);
  espera->setInterval(200);
  auto olhar = [vigia] {
    for (const QString &a : arquivosDoVisual())
      if (QFileInfo::exists(a) && !vigia->files().contains(a) && !vigia->directories().contains(a)) vigia->addPath(a);
  };
  olhar();
  connect(vigia, &QFileSystemWatcher::fileChanged, espera, qOverload<>(&QTimer::start));
  connect(vigia, &QFileSystemWatcher::directoryChanged, espera, qOverload<>(&QTimer::start));
  connect(espera, &QTimer::timeout, this, [this, olhar] { olhar(); applyTheme(); });
}
void MainWindow::setInventory(QList<Gpu> list) {
  gpus = list;
  QSignalBlocker block(gpuSelect);
  gpuSelect->clear();
  for (const auto &g : gpus)
    gpuSelect->addItem(g.name + " · " + g.pci);
  if (gpus.isEmpty())
    gpuSelect->addItem("Nenhuma GPU DRM disponível");
  int preferred=0;QString saved=QSettings().value("graphics/preferredPci").toString();
  for(int n=0;n<gpus.size();++n)if(gpus[n].pci==saved)preferred=n;
  gpuSelect->setCurrentIndex(preferred);chooseGpu(preferred);
  emit configureOverlay(overlayConfig.json());
}
void MainWindow::chooseGpu(int index) {
  selected = index;
  latest = {};
  cachedVulkan = {};
  telemetryHistory = {};
  refreshThreeDFeatures();
  for (auto *v : values)
    v->setText("N/D");
  emit selectGpu(index);
  applyTheme();
  refreshSpecs();
  refreshHistories();
  refreshFeedback();

  for (auto *input : tuningInputs) input->setEnabled(false);
  for (auto *button : tuningButtons) button->setEnabled(false);
  if (automaticFans) automaticFans->setEnabled(false);
  if (restoreTuningButton) restoreTuningButton->setEnabled(false);
  coreOffset->setEnabled(false);
  memOffset->setEnabled(false);
  applyCore->setEnabled(false);
  applyMem->setEnabled(false);

  if (index >= 0 && index < gpus.size())
    status->setText(offline
                        ? "PRÉVIA · dados fictícios"
                        : gpus[index].name + " · " + gpus[index].driver + " · " + gpus[index].pci);
}
QWidget *MainWindow::dashboard() {
  auto *p = page("Placa de vídeo");
  auto *l = qobject_cast<QVBoxLayout *>(p->layout());
  auto *main = new QGridLayout;
  main->setSpacing(10);
  sensorGrid = new QGridLayout;
  sensorGrid->setSpacing(10);
  int i = 0;
  for (const auto &m : metricDefinitions()) {
    const bool big = mainSensors().contains(m.key);
    auto *card = new NeonCard(m.label);
    metricCards[m.key] = card;
    auto *value = label("N/D", big ? 27 : 17);
    value->setWordWrap(false);
    values[m.key] = value;
    card->body()->addWidget(value);
    if (big) {
      card->setHistory(true);
      main->addWidget(card, 0, mainSensors().indexOf(m.key));
    } else {
      card->setCompact(true);
      sensorGrid->addWidget(card, i / 4, i % 4);
      ++i;
    }
  }
  for (int c = 0; c < 4; ++c) { main->setColumnStretch(c, 1); sensorGrid->setColumnStretch(c, 1); }
  l->addLayout(main);
  l->addLayout(sensorGrid);
  missingSensors = ajuda({});
  l->addWidget(missingSensors);
  l->addStretch();
  return p;
}
// Só os sensores que a placa informa ocupam lugar; os outros são citados numa linha.
void MainWindow::arrangeSensors(const QJsonObject &o) {
  QStringList present, missing;
  for (const auto &m : metricDefinitions())
    if (!mainSensors().contains(m.key)) {
      if (o[m.key].isDouble()) present << m.key;
      else if (!m.key.startsWith("fps")) missing << m.label;
    }
  if (sensorsArranged && present == shownSensors) return;
  sensorsArranged = true;
  shownSensors = present;
  for (const auto &m : metricDefinitions())
    if (!mainSensors().contains(m.key)) { sensorGrid->removeWidget(metricCards[m.key]); metricCards[m.key]->hide(); }
  for (int i = 0; i < present.size(); ++i) { sensorGrid->addWidget(metricCards[present[i]], i / 4, i % 4); metricCards[present[i]]->show(); }
  missingSensors->setText(missing.isEmpty() ? QString() : "Sem leitura nesta placa ou neste driver: " + missing.join(", ").toLower().replace("vram", "VRAM").replace("gpu", "GPU").replace("cpu", "CPU").replace("rpm", "RPM") + ".");
}
void MainWindow::updateSnapshot(QJsonObject o) {
  if (!gpus.isEmpty() && o["pci"].toString() != gpus.value(selected).pci && !offline)
    return;
  latest = o;
  if (stability) { stability->add(o); refreshStability(); }
  trackBottleneckMemory();
  updateCpu(o);
  if(gameFramePlot) gameFramePlot->setSamples(o["frameTimes"].toArray());
  helperInfo->setText(
      offline ? "Visualização offline: ajustes indisponíveis"
      : o["wslReadOnly"].toBool() ? "WSL: sensores reais via NVML; ajustes disponíveis somente em Linux nativo"
      : !trustedHelper()
          ? "Ajustes bloqueados: helper não instalado ou permissões inadequadas; consulte README"
      : !o["temp"].isDouble() ? "Ajustes bloqueados: temperatura confiável indisponível"
                              : "Helper de clocks instalado · autenticação do sistema exigida · "
                                "ajustes conforme suporte do driver");
  refreshTuningControls(o);
  if (values.contains("fanRpm")) {
    bool hwmon = false;
    for (auto fan : o["fans"].toArray())
      if (fan.toObject()["source"].toString() == "hwmon")
        hwmon = true;
    values["fanRpm"]->setToolTip(hwmon ? "Tacômetro exposto pelo hwmon"
                                       : "NVML: velocidade pretendida reportada pelo driver; pode "
                                         "diferir da velocidade física");
  }

  values["usage"]->setToolTip(o["usageSource"].toString("Leitura global do driver"));
  for (auto it = values.begin(); it != values.end(); ++it)
    it.value()->setText(displayMetric(o, it.key()));
  for (auto it = metricCards.begin(); it != metricCards.end(); ++it)
    it.value()->setReading(o, it.key(), QColor(themeAccent()));
  arrangeSensors(o);
  refreshSpecs();
  if (fpsInfo) {
    const QString source = o["fpsSource"].toString();
    fpsInfo->setText(!source.isEmpty() ? "FPS: " + source + (o.contains("fps") ? QString(" · %1 FPS").arg(o["fps"].toDouble(), 0, 'f', 0) : QString())
                     : !o["fpsListening"].toBool() ? "FPS: receptor indisponível (outra cópia do " APP_NAME " aberta?)"
                     : o["fpsLayer"].toBool()       ? "FPS: aguardando um jogo Vulkan/Proton apresentar quadros"
                                                    : "FPS: ative o FPS automático ou use gpu-pro-fps %command%");
  }
  processInfo->setText(o["processAlive"].toBool()
                           ? QString("%1 · PID %2 · CPU %3% · RAM %4 MiB")
                                 .arg(o["processName"].toString())
                                 .arg(o["processPid"].toInt())
                                 .arg(o.contains("processCpu")
                                          ? QString::number(o["processCpu"].toDouble(), 'f', 1)
                                          : "N/D")
                                 .arg(o.contains("processRamMiB")
                                          ? QString::number(o["processRamMiB"].toDouble(), 'f', 0)
                                          : "N/D")
                           : "Nenhum processo acompanhado · métricas GPU são "
                             "do dispositivo inteiro");
  int row = 0;
  for (const auto &m : metricDefinitions()) {
    processTable->setRowHidden(row,m.key.startsWith("fps")&&!overlayConfig.fields.contains(m.key));
    processTable->setItem(row, 0, new QTableWidgetItem(m.label));
    processTable->setItem(row++, 1, new QTableWidgetItem(displayMetric(o, m.key)));
  }
  if (!sessionClocks.contains(deviceKey(gpus.value(selected))) && o.contains("coreCurrent"))
    sessionClocks[deviceKey(gpus.value(selected))] = o;
  for (QString domain : {"core", "mem"}) {
    auto *slider = domain == "core" ? coreOffset : memOffset;
    auto *apply = domain == "core" ? applyCore : applyMem;
    auto *display = domain == "core" ? coreValue : memValue;
    bool available = o[domain + "Min"].isDouble() && o[domain + "Max"].isDouble() &&
                     o[domain + "Current"].isDouble();
    bool initial = !slider->isEnabled();
    slider->setEnabled(available && !offline && !testActive);
    auto *entry = domain == "core" ? coreEntry : memEntry;
    entry->setEnabled(available && !offline && !testActive);
    if (available) {
      if (auto *validator = qobject_cast<const QIntValidator *>(entry->validator()))
        const_cast<QIntValidator *>(validator)->setRange(o[domain + "Min"].toInt(),
                                                         o[domain + "Max"].toInt());
      if (initial && !entry->hasFocus())
        entry->setText(QString::number(o[domain + "Current"].toInt()));
    }
    apply->setEnabled(available && !offline && !testActive && trustedHelper() &&
                      o["temp"].isDouble());
    if (available) {
      QSignalBlocker block(slider);
      slider->setRange(o[domain + "Min"].toInt(), o[domain + "Max"].toInt());
      if (initial)
        slider->setValue(o[domain + "Current"].toInt());
      display->setText(QString("%1: %2 MHz · atual: %3 MHz · faixa %4–%5")
                           .arg(o[domain + "Mode"].toString() == "offset" ? "Offset" : "Máximo")
                           .arg(slider->value())
                           .arg(o[domain + "Current"].toInt())
                           .arg(slider->minimum())
                           .arg(slider->maximum()));
    } else
      display->setText("Controle não exposto pelo driver");
  }
  trialButton->setEnabled(!offline && !testActive && trustedHelper() &&
                          gpus.value(selected).vendor == "NVIDIA" && o["temp"].isDouble() &&
                          o["temp"].toDouble() < 60 && o["coreCurrent"].isDouble() &&
                          o["memCurrent"].isDouble());
  if (testActive || codecSuite.busy()) {
    telemetryHistory.append(o);
    if (telemetryHistory.size() > 240)
      telemetryHistory.removeAt(0);
  }
  if (o["error"].isString())
    status->setText(o["error"].toString());
}
QWidget *MainWindow::profiles() {
  auto *p = page("Jogos e filtros 3D");
  auto *l = qobject_cast<QVBoxLayout *>(p->layout());
  auto *grid = new QGridLayout;
  auto *identity = group("Jogo / aplicativo", grid, 0, 0, 2);
  auto *form = new QFormLayout(identity);
  profileName = new QLineEdit("Meu jogo");
  profileExe = new QLineEdit;
  profileArgs = new QLineEdit;
  auto *browse = new QPushButton("Selecionar executável");
  form->addRow("Nome do perfil", profileName);
  form->addRow(browse, profileExe);
  form->addRow("Argumentos", profileArgs);
  connect(browse, &QPushButton::clicked, this, [this] {
    QString f = QFileDialog::getOpenFileName(this, "Executável do jogo");
    if (!f.isEmpty())
      profileExe->setText(f);
  });
  auto *sync = group("Monitoramento & limite", grid, 1, 0);
  auto *sl = new QFormLayout(sync);
  profileHud = new QCheckBox("Usar MangoHud no lançamento");
  profileHud->setChecked(true);
  fpsLimit = new QSpinBox;
  fpsLimit->setRange(0, 500);
  fpsLimit->setSuffix(" FPS (0 = livre)");
  sl->addRow(profileHud);
  sl->addRow("Limite de FPS", fpsLimit);
  auto *filters = group("Pós-processamento Vulkan · vkBasalt", grid, 1, 1);
  auto *fl = new QFormLayout(filters);
  profileFilters = new QCheckBox("Ativar filtros reais no lançamento");
  sharp = new QDoubleSpinBox;
  sharp->setRange(0, 1);
  sharp->setSingleStep(.05);
  sharp->setValue(.5);
  filterAA = new QComboBox;
  filterAA->addItems({"Somente nitidez CAS", "CAS + FXAA", "CAS + SMAA"});
  fl->addRow(profileFilters);
  fl->addRow("Nitidez", sharp);
  fl->addRow("Filtro", filterAA);
  auto *upscale = group("Escalonamento espacial · Gamescope", grid, 2, 0);
  auto *ul = new QFormLayout(upscale);
  profileFsr = new QCheckBox("Usar filtro FSR espacial");
  profileResolution = new QComboBox;
  profileResolution->addItems(
      {"1280x720 → 1920x1080", "1920x1080 → 2560x1440", "2560x1440 → 3840x2160"});
  ul->addRow(profileFsr);
  ul->addRow(profileResolution);
  auto *tech = group("Proton · DLSS, ray tracing e HDR", grid, 2, 1);
  auto *tl = new QVBoxLayout(tech);
  buildThreeDProfileOptions(ul, tl);
  l->addLayout(grid);
  auto *actions = new QHBoxLayout;
  auto *save = button("Gravar perfil e comando da Steam", actions);
  auto *load = button("Carregar perfil", actions);
  connect(load, &QPushButton::clicked, this, [this] {
    if (offline)
      return;
    QString path = QFileDialog::getOpenFileName(this, "Carregar perfil", configRoot() + "/profiles",
                                                "Perfil (profile.json)");
    if (path.isEmpty())
      return;
    auto p = QJsonDocument::fromJson(readText(path).toUtf8()).object();
    if (!p.contains("name") || !p["arguments"].isArray()) {
      notify("Perfil inválido");
      return;
    }
    profileName->setText(p["name"].toString());
    profileExe->setText(p["executable"].toString());
    QStringList args;
    for (auto v : p["arguments"].toArray())
      args << v.toString();
    // QProcess::splitCommand uses triple quotes for a literal quote inside a quoted argument.
    QStringList quoted;
    for (QString arg : args) {
      arg.replace('"', "\"\"\"");
      quoted << "\"" + arg + "\"";
    }
    profileArgs->setText(quoted.join(' '));
    profileHud->setChecked(p["mangohud"].toBool());
    profileFilters->setChecked(p["vkbasalt"].toBool());
    profileFsr->setChecked(p["gamescopeFsr"].toBool());
    fpsLimit->setValue(p["fpsLimit"].toInt());
    sharp->setValue(p["sharpness"].toDouble(.5));
    filterAA->setCurrentIndex(qBound(0, p["aaIndex"].toInt(), 2));
    profileResolution->setCurrentIndex(qBound(0, p["resolutionIndex"].toInt(), 2));
    loadThreeDProfileOptions(p);
    log("Perfil carregado: " + path);
  });
  auto *launch = button("Iniciar jogo com perfil", actions);
  launch->setProperty("pri", true);
  l->addLayout(actions);
  launchText = new QPlainTextEdit;
  launchText->setReadOnly(true);
  launchText->setMaximumHeight(135);
  launchText->setPlaceholderText("O comando de inicialização aparecerá após gravar o perfil.");
  l->addWidget(launchText);
  l->addWidget(ajuda("Cada perfil vale só para o jogo iniciado com ele. A placa usada pelo jogo continua sendo escolhida pelo driver ou pelo lançador."));
  l->addStretch();
  connect(save, &QPushButton::clicked, this, &MainWindow::saveProfile);
  connect(launch, &QPushButton::clicked, this, &MainWindow::launchProfile);
  if (offline) {
    save->setEnabled(false);
    load->setEnabled(false);
    launch->setEnabled(false);
  }
  auto *support = page("O que a sua placa suporta");
  buildThreeDFeatures(qobject_cast<QVBoxLayout *>(support->layout()));
  auto *tabs = new QTabWidget;
  tabs->addTab(scrollPage(p), "Perfil do jogo");
  tabs->addTab(scrollPage(support), "O que a sua placa suporta");
  return tabs;
}
void MainWindow::saveProfile() {
  savedProfile.clear();
  if (offline)
    return;
  QString id = QUuid::createUuid().toString(QUuid::WithoutBraces);
  QString dir = configRoot() + "/profiles/" + id;
  QDir().mkpath(dir);
  QString error;
  QString effects = filterAA->currentIndex() == 1   ? "cas:fxaa"
                    : filterAA->currentIndex() == 2 ? "cas:smaa"
                                                    : "cas";
  QByteArray mh = QString("fps\nframetime\ngpu_stats\ngpu_temp\nvram\ncpu_"
                          "stats\nram\nposition=top-left\nfont_size=24\nfps_limit=%1\n")
                      .arg(fpsLimit->value())
                      .toUtf8();
  QByteArray vb = QString("effects = %1\ncasSharpness = %2\n")
                      .arg(effects)
                      .arg(sharp->value(), 0, 'f', 2)
                      .toUtf8();
  if (!writeFile(dir + "/MangoHud.conf", mh, error) ||
      !writeFile(dir + "/vkBasalt.conf", vb, error)) {
    notify("Falha ao gravar perfil", error);
    return;
  }
  QStringList env;
  if (profileHud->isChecked())
    env << "MANGOHUD=1" << "MANGOHUD_CONFIGFILE=" + dir + "/MangoHud.conf";
  if (profileFilters->isChecked())
    env << "ENABLE_VKBASALT=1"
        << "VKBASALT_CONFIG_FILE=" + dir + "/vkBasalt.conf";
  QStringList wrapper;
  if (profileFsr->isChecked()) {
    QStringList dimensions =
        profileResolution->currentIndex() == 0   ? QStringList{"1280", "720", "1920", "1080"}
        : profileResolution->currentIndex() == 1 ? QStringList{"1920", "1080", "2560", "1440"}
                                                 : QStringList{"2560", "1440", "3840", "2160"};
    wrapper = {"gamescope",   "-w", dimensions[0], "-h", dimensions[1], "-W",
               dimensions[2], "-H", dimensions[3], "-F", "fsr",         "--"};
  }
  if (profileHud->isChecked())
    wrapper << "mangohud" << "--dlsym";
  QJsonObject extras;
  applyThreeDProfileOptions(env, wrapper, extras);
  // The wrapper receives literal argv; no user-supplied command is evaluated by
  // a shell.
  QString script = "#!/bin/sh\n";
  for (const auto &variable : env)
    script += "export " + quote(variable) + "\n";
  script += "exec ";
  for (const auto &arg : wrapper)
    script += quote(arg) + " ";
  script += "\"$@\"\n";
  QString launcher = dir + "/launch.sh";
  if (!writeFile(launcher, script.toUtf8(), error)) {
    notify("Falha ao gravar launcher", error);
    return;
  }
  if (!QFile::setPermissions(launcher, QFileDevice::ReadOwner | QFileDevice::WriteOwner |
                                           QFileDevice::ExeOwner)) {
    notify("Falha ao habilitar launcher");
    return;
  }
  QJsonObject profile = {
      {"name", profileName->text()},
      {"executable", profileExe->text()},
      {"arguments", QJsonArray::fromStringList(QProcess::splitCommand(profileArgs->text()))},
      {"environment", QJsonArray::fromStringList(env)},
      {"wrapper", QJsonArray::fromStringList(wrapper)},
      {"gpuMonitored", gpus.value(selected).pci},
      {"mangohud", profileHud->isChecked()},
      {"fpsLimit", fpsLimit->value()},
      {"sharpness", sharp->value()},
      {"aaIndex", filterAA->currentIndex()},
      {"gamescopeFsr", profileFsr->isChecked()},
      {"resolutionIndex", profileResolution->currentIndex()},
      {"vkbasalt", profileFilters->isChecked()}};
  for (auto it = extras.begin(); it != extras.end(); ++it) profile[it.key()] = it.value();
  if (!saveJson(dir + "/profile.json", profile, &error)) {
    notify("Falha ao gravar perfil", error);
    return;
  }
  savedProfile = dir;
  launchText->setPlainText("Steam · opções de inicialização:\n" + quote(launcher) +
                           " %command%\n\nPerfil: " + dir +
                           "\nMangoHud: wrapper --dlsym quando habilitado. Flatpak/Steam Runtime "
                           "podem exigir a instalação correspondente dentro do runtime.");
  notify("Perfil gravado", dir);
}
void MainWindow::launchProfile() {
  if (driverBusy) { notify("Aguarde a atualização de drivers terminar"); return; }
  if (offline)
    return;
  saveProfile();
  if (savedProfile.isEmpty())
    return;
  auto o = QJsonDocument::fromJson(readText(savedProfile + "/profile.json").toUtf8()).object();
  QString exe = o["executable"].toString();
  QFileInfo info(exe);
  if (!info.isAbsolute() || !info.isExecutable() || !info.isFile()) {
    notify("Selecione um executável válido");
    return;
  }
  if (o["mangohud"].toBool() && QStandardPaths::findExecutable("mangohud").isEmpty()) {
    notify("MangoHud não encontrado");
    return;
  }
  if (gameMode && gameMode->isChecked() && QStandardPaths::findExecutable("gamemoderun").isEmpty()) {
    notify("GameMode não encontrado");
    return;
  }
  if (profileFsr->isChecked() && QStandardPaths::findExecutable("gamescope").isEmpty()) {
    notify("Gamescope não encontrado");
    return;
  }
  if (profileFilters->isChecked()) {
    bool present = false;
    for (QString path :
         QStringList{"/usr/share/vulkan/implicit_layer.d", "/etc/vulkan/implicit_layer.d",
                     QDir::homePath() + "/.local/share/vulkan/implicit_layer.d"})
      if (!QDir(path).entryList({"*vkBasalt*.json", "*vkbasalt*.json"}, QDir::Files).isEmpty())
        present = true;
    if (!present) {
      notify("vkBasalt não encontrado; perfil de filtros não pode ser aplicado");
      return;
    }
  }
  QStringList args;
  for (auto arg : o["arguments"].toArray())
    args << arg.toString();
  args.prepend(exe);
  QProcess game;
  auto gameEnv=nativeEnvironment();QString preferred=QSettings().value("graphics/preferredPci").toString();
  for(auto g:gpus)if(!preferred.isEmpty()&&g.pci==preferred) {
    if(g.vendor=="NVIDIA"){gameEnv.insert("__NV_PRIME_RENDER_OFFLOAD","1");gameEnv.insert("__GLX_VENDOR_LIBRARY_NAME","nvidia");gameEnv.insert("__VK_LAYER_NV_optimus","NVIDIA_only");}
    else {gameEnv.insert("DRI_PRIME","pci-"+QString(g.pci).replace(':','_').replace('.','_'));gameEnv.remove("__NV_PRIME_RENDER_OFFLOAD");gameEnv.remove("__GLX_VENDOR_LIBRARY_NAME");gameEnv.remove("__VK_LAYER_NV_optimus");}
  }
  game.setProcessEnvironment(gameEnv);
  game.setProgram(savedProfile + "/launch.sh");
  game.setArguments(args);
  game.setWorkingDirectory(info.absolutePath());
  qint64 pid = 0;
  if (!game.startDetached(&pid)) {
    notify("Falha ao iniciar jogo");
    return;
  }
  emit trackProcess(int(pid));
  notify("Jogo iniciado com perfil",
         QString("PID inicial %1; selecione o processo do jogo se o launcher "
                 "criar outro PID")
             .arg(pid));
}
void MainWindow::refreshFpsLayerButton() {
  if (!fpsLayerButton) return;
  const bool system = !FpsLayer::systemManifest().isEmpty(), user = QFileInfo::exists(FpsLayer::userManifest());
  fpsLayerButton->setText(system ? "FPS automático ativo (pacote)" : user ? "Desativar FPS automático" : "Ativar FPS automático");
  fpsLayerButton->setEnabled(!system && (user || !FpsLayer::libraryNextToApp().isEmpty()));
}
QWidget *MainWindow::monitor() {
  auto *p = page("HUD nos jogos");
  auto *l = qobject_cast<QVBoxLayout *>(p->layout());
  auto *readings = page("Leituras");
  auto *rl = qobject_cast<QVBoxLayout *>(readings->layout());
  auto *fields = page("O que mostrar");
  auto *fieldLayout = qobject_cast<QVBoxLayout *>(fields->layout());
  auto *game = new QGroupBox("Jogo acompanhado");
  auto *gl = new QVBoxLayout(game);
  auto *bar = new QHBoxLayout;
  processSelect = new QComboBox;
  processSelect->setMinimumWidth(220);
  bar->addWidget(processSelect, 1);
  auto *refresh = button("Atualizar lista", bar);
  auto *track = button("Acompanhar", bar);
  auto *stop = button("Parar", bar);
  gl->addLayout(bar);
  processInfo = label("Nenhum processo acompanhado");
  gl->addWidget(processInfo);
  // FPS sem MangoHud: camada Vulkan do GPU-PRO (Vulkan nativo e Proton/DXVK/VKD3D) e, para OpenGL,
  // o lançador gpu-pro-fps. Sem PID escolhido, o jogo é detectado automaticamente.
  auto *fpsBar = new QHBoxLayout;
  fpsInfo = label("FPS: aguardando um jogo");
  fpsInfo->setWordWrap(true);
  fpsBar->addWidget(fpsInfo, 1);
  fpsLayerButton = button("Ativar FPS automático", fpsBar);
  gl->addLayout(fpsBar);
  gl->addWidget(ajuda("O jogo é detectado sozinho; escolha um processo só se quiser fixar. O contador vale para Vulkan e para DirectX 9 a 12 pelo Proton, "
                     "inclusive em Steam, Lutris, Heroic e Bottles em Flatpak. Jogos já abertos contam depois de reiniciar; se instalou um lançador agora, "
                     "abra o " APP_NAME " de novo. Jogos OpenGL nativos na Steam: use  gpu-pro-fps %command%  nas opções de inicialização."));
  connect(fpsLayerButton, &QPushButton::clicked, this, [this] {
    QString error;
    if (!FpsLayer::systemManifest().isEmpty()) {
      notify("FPS automático", "A camada do " APP_NAME " já foi instalada pelo pacote do sistema.");
    } else if (QFileInfo::exists(FpsLayer::userManifest())) {
      if (FpsLayer::removeForUser(error)) notify("FPS automático desativado", "Camada removida de " + FpsLayer::userManifest());
      else notify("Falha ao desativar o FPS automático", error);
    } else if (FpsLayer::installForUser(error)) {
      notify("FPS automático ativado", "Camada Vulkan instalada em " + FpsLayer::userManifest() + ". Abra ou reinicie o jogo.");
    } else {
      notify("Falha ao ativar o FPS automático", error);
    }
    refreshFpsLayerButton();
  });
  refreshFpsLayerButton();
  connect(refresh, &QPushButton::clicked, this, &MainWindow::refreshProcesses);
  connect(track, &QPushButton::clicked, this, [this] {
    if (!offline)
      emit trackProcess(processSelect->currentData().toInt());
  });
  connect(stop, &QPushButton::clicked, this, [this] { emit trackProcess(0); });
  auto *config = new QGroupBox("HUD na tela");
  auto *form = new QGridLayout(config);
  form->setHorizontalSpacing(14);
  form->setVerticalSpacing(10);
  form->setColumnStretch(1, 1);
  form->setColumnStretch(3, 1);
  hudEnabled = new QCheckBox("Mostrar o HUD");
  hudEnabled->setChecked(false);
  onlyGame = new QCheckBox("Só com o jogo acompanhado aberto");
  onlyGame->setChecked(overlayConfig.onlyGame);
  form->addWidget(hudEnabled, 0, 0, 1, 2);
  form->addWidget(onlyGame, 0, 2, 1, 2);
  layoutChoice = new QComboBox;
  layoutChoice->addItem("Lista vertical", "list");
  layoutChoice->addItem("Faixa compacta", "compact");
  layoutChoice->addItem("Duas colunas", "columns");
  layoutChoice->setCurrentIndex(qMax(0, layoutChoice->findData(overlayConfig.layout)));
  anchorChoice = new QComboBox;
  for (auto item : QList<QPair<QString, QString>>{{"Superior esquerdo", "top-left"},
                                                  {"Superior direito", "top-right"},
                                                  {"Superior centralizado", "top-center"},
                                                  {"Inferior esquerdo", "bottom-left"},
                                                  {"Inferior direito", "bottom-right"},
                                                  {"Centro", "center"},
                                                  {"Coordenadas no monitor", "custom"}})
    anchorChoice->addItem(item.first, item.second);
  anchorChoice->setCurrentIndex(qMax(0, anchorChoice->findData(overlayConfig.anchor)));
  monitorChoice = new QComboBox;
  int n = 0;
  for (auto *s : QGuiApplication::screens())
    monitorChoice->addItem(QString("%1 · %2").arg(n++).arg(s->name()));
  monitorChoice->setCurrentIndex(
      qBound(0, overlayConfig.monitor, qMax(0, monitorChoice->count() - 1)));
  auto spin = [](int lo, int hi, int v) {
    auto *s = new QSpinBox;
    s->setRange(lo, hi);
    s->setValue(v);
    return s;
  };
  hudX = spin(-16384, 16384, overlayConfig.x);
  hudY = spin(-16384, 16384, overlayConfig.y);
  hudWidth = spin(220, 1600, overlayConfig.width);
  hudFont = spin(9, 40, overlayConfig.font);
  hudOpacity = spin(0, 100, overlayConfig.opacity);
  // Igual à versão Windows: onde o HUD aparece e cores da fonte, do título e do gráfico.
  hudMode = new QComboBox;
  hudMode->addItem("No jogo · sempre no topo", "game");
  hudMode->addItem("Área de trabalho · atrás das janelas", "desktop");
  hudMode->setCurrentIndex(overlayConfig.mode == "desktop" ? 1 : 0);
  hudOpacity->setSuffix(" %");
  for (auto *s : {hudX, hudY, hudWidth, hudFont}) s->setSuffix(" px");
  auto put = [form](int row, int col, const QString &name, QWidget *field) {
    form->addWidget(new QLabel(name), row, col);
    form->addWidget(field, row, col + 1);
  };
  put(1, 0, "Onde aparece", hudMode);
  put(1, 2, "Monitor", monitorChoice);
  put(2, 0, "Formato", layoutChoice);
  put(2, 2, "Posição", anchorChoice);
  put(3, 0, "Distância horizontal", hudX);
  put(3, 2, "Distância vertical", hudY);
  auto *look = new QGroupBox("Aparência do HUD");
  form = new QGridLayout(look);
  form->setHorizontalSpacing(14);
  form->setVerticalSpacing(10);
  form->setColumnStretch(1, 1);
  form->setColumnStretch(3, 1);
  auto place = [form](int row, int col, const QString &name, QWidget *field) {
    form->addWidget(new QLabel(name), row, col);
    form->addWidget(field, row, col + 1);
  };
  place(0, 0, "Largura", hudWidth);
  place(0, 2, "Tamanho da letra", hudFont);
  place(1, 0, "Fundo", hudOpacity);
  connect(hudMode, qOverload<int>(&QComboBox::currentIndexChanged), this, [this] { saveOverlay(); log(QString("HUD: modo ") + (hudMode->currentIndex() == 1 ? "área de trabalho" : "jogo")); });
  auto *colors = new QHBoxLayout;
  for (auto [title, target, allowAuto] : std::initializer_list<std::tuple<QString, QString *, bool>>{
           {"Cor da fonte", &overlayConfig.textColor, false}, {"Cor do título", &overlayConfig.titleColor, true}, {"Cor do gráfico", &overlayConfig.graphColor, true}}) {
    auto *pick = new QPushButton(title);
    auto paint = [pick, target] { pick->setStyleSheet(*target == "auto" ? QString() : QString("QPushButton{border-left:14px solid %1;}").arg(*target)); };
    paint();
    connect(pick, &QPushButton::clicked, this, [this, pick, target, allowAuto, title, paint] {
      QColorDialog dialog(*target == "auto" ? QColor("#76b900") : QColor(*target), this);
      dialog.setWindowTitle(title + (allowAuto ? " · Cancelar volta à cor da GPU" : ""));
      if (dialog.exec() == QDialog::Accepted) *target = dialog.selectedColor().name();
      else if (allowAuto) *target = "auto";
      paint();
      saveOverlay();
    });
    colors->addWidget(pick);
  }
  colors->addStretch();
  form->addLayout(colors, 1, 2, 1, 2);
  // Os campos por assunto, na mesma ordem em que aparecem no HUD
  const QList<QPair<QString, QList<Metric>>> groups = [] {
    QList<Metric> gpu, fps, system = systemMetricDefinitions();
    for (const auto &m : metricDefinitions()) (m.key.startsWith("fps") ? fps : m.key.startsWith("cpu") ? system : gpu) << m;
    return QList<QPair<QString, QList<Metric>>>{{"Jogo", fps}, {"Placa de vídeo", gpu}, {"Processador, memória e disco", system}};
  }();
  QGridLayout *gameFields = nullptr;
  for (const auto &[title, metrics] : groups) {
    auto *box = new QGroupBox(title);
    auto *grid = new QGridLayout(box);
    grid->setVerticalSpacing(10);
    if (!gameFields) gameFields = grid;
    for (int c = 0; c < 4; ++c) grid->setColumnStretch(c, 1);
    int i = 0;
    for (const auto &m : metrics) {
      auto *check = new QCheckBox(m.label);
      check->setChecked(overlayConfig.fields.contains(m.key));
      hudFields[m.key] = check;
      grid->addWidget(check, i / 4, i % 4);
      ++i;
    }
    fieldLayout->addWidget(box);
  }
  hudFrametime = new QCheckBox("Gráfico do tempo de cada quadro (ms)");
  hudFrametime->setChecked(overlayConfig.frametimeGraph);
  hudLogFile = new QLineEdit(overlayConfig.frametimeLog);
  hudLogFile->setPlaceholderText("CSV em gravação com a coluna frametime (ms); tem prioridade sobre o contador");
  auto *browseLog = new QPushButton("Escolher CSV");
  gameFields->addWidget(hudFrametime, 1, 0, 1, 4);
  auto *source = new QGroupBox("Ler o FPS de um arquivo (opcional)");
  auto *sourceRow = new QHBoxLayout(source);
  sourceRow->addWidget(hudLogFile, 1);
  sourceRow->addWidget(browseLog);
  fieldLayout->addWidget(source);
  connect(browseLog,&QPushButton::clicked,this,[this] {
    auto path=QFileDialog::getOpenFileName(this,"Log de frametime do jogo",QDir::homePath(),"CSV (*.csv)");
    if(!path.isEmpty())hudLogFile->setText(path);
  });
  fieldLayout->addWidget(ajuda("Média, máximo e 1% mais lentos usam até 240 quadros; o 1% mais lentos precisa de 100. Sem leitura, aparece N/D."));
  fieldLayout->addStretch();
  auto *apply = new QPushButton("Aplicar agora");
  apply->setProperty("pri", true);
  l->addWidget(config);
  l->addWidget(look);
  l->addWidget(game);
  auto *applyRow = new QHBoxLayout;
  applyRow->addWidget(apply);
  applyRow->addWidget(ajuda("As mudanças valem na hora. O HUD não recebe cliques; Alt+Q mostra e esconde (X11)."), 1);
  l->addLayout(applyRow);
  l->addStretch();
  gameFramePlot=new HistoryPlot; gameFramePlot->caption="Tempo de cada quadro do jogo (ms) · últimos 240";
  gameFramePlot->setMinimumHeight(150); rl->addWidget(gameFramePlot);
  processTable = new QTableWidget(metricDefinitions().size(), 2);
  processTable->setMinimumHeight(440);
  processTable->setHorizontalHeaderLabels({"Leitura", "Valor"});
  processTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
  processTable->verticalHeader()->hide();
  processTable->setShowGrid(false);
  processTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
  rl->addWidget(processTable, 1);
  connect(apply, &QPushButton::clicked, this, &MainWindow::saveOverlay);
  connect(hudEnabled, &QCheckBox::toggled, this, [this] { saveOverlay(); });
  hudEditTimer.setSingleShot(true);
  hudEditTimer.setInterval(120);
  connect(&hudEditTimer,&QTimer::timeout,this,&MainWindow::saveOverlay);
  auto schedule=[this] { hudEditTimer.start(); };
  for(auto *combo:{layoutChoice,anchorChoice,monitorChoice})
    connect(combo,qOverload<int>(&QComboBox::currentIndexChanged),this,schedule);
  for(auto *spin:{hudX,hudY,hudWidth,hudFont,hudOpacity})
    connect(spin,qOverload<int>(&QSpinBox::valueChanged),this,schedule);
  connect(onlyGame,&QCheckBox::toggled,this,schedule);
  connect(hudFrametime,&QCheckBox::toggled,this,schedule);
  connect(hudLogFile,&QLineEdit::textChanged,this,schedule);
  for(auto *field:hudFields)connect(field,&QCheckBox::toggled,this,schedule);
  if (offline) {
    apply->setEnabled(false);
    hudEnabled->setEnabled(false);
    track->setEnabled(false);
    refresh->setEnabled(false);
  }
  auto *tabs = new QTabWidget;
  tabs->addTab(scrollPage(p), "HUD");
  tabs->addTab(scrollPage(fields), "O que mostrar");
  tabs->addTab(scrollPage(readings), "Leituras agora");
  return tabs;
}
void MainWindow::saveOverlay() {
  if (!overlayConfig.enabled && hudEnabled->isChecked())
    hudFailures = 0;
  overlayConfig.enabled = hudEnabled->isChecked();
  overlayConfig.onlyGame = onlyGame->isChecked();
  overlayConfig.monitor = monitorChoice->currentIndex();
  overlayConfig.layout = layoutChoice->currentData().toString();
  overlayConfig.anchor = anchorChoice->currentData().toString();
  overlayConfig.x = hudX->value();
  overlayConfig.y = hudY->value();
  overlayConfig.width = hudWidth->value();
  overlayConfig.font = hudFont->value();
  overlayConfig.opacity = hudOpacity->value();
  overlayConfig.frametimeGraph = hudFrametime->isChecked();
  overlayConfig.frametimeLog = hudLogFile->text().trimmed();
  overlayConfig.mode = hudMode->currentData().toString();
  overlayConfig.fields.clear();
  QList<Metric> hudMetrics = metricDefinitions();
  hudMetrics += systemMetricDefinitions();
  for (const auto &m : hudMetrics)
    if (hudFields.contains(m.key) && hudFields[m.key]->isChecked())
      overlayConfig.fields << m.key;
  int metricRow=0;
  for(const auto &m:metricDefinitions()) {if(m.key.startsWith("fps"))processTable->setRowHidden(metricRow,!overlayConfig.fields.contains(m.key));++metricRow;}
  QString error;
  if (!offline && !saveJson(configRoot() + "/overlay.json", overlayConfig.json(), &error))
    notify("Configuração não salva", error);
  emit configureOverlay(overlayConfig.json());
  if (overlayConfig.enabled && hud.state() == QProcess::NotRunning)
    startHud();
}
void MainWindow::startHud() {
  if (offline || closing || hud.state() != QProcess::NotRunning)
    return;
  if (restartClock.isValid() && restartClock.elapsed() < 3000)
    return;
  restartClock.restart();
  hudToken.clear();
  for (int i = 0; i < 8; ++i)
    hudToken += QString::number(QRandomGenerator::system()->generate(), 16).rightJustified(8, '0');
  hudReady = false;
  hudOutput.clear();
  hud.setProgram(QCoreApplication::applicationFilePath());
  hud.setArguments({"--overlay-child", "--owner",
                    QString::number(QCoreApplication::applicationPid()), "--token", hudToken});
  hud.start();
  QString generation = hudToken;
  QTimer::singleShot(5000, this, [this, generation] {
    if (hudToken == generation && !hudReady && hud.state() != QProcess::NotRunning) {
      log("HUD não sinalizou prontidão em 5 s");
      hud.kill();
    }
  });
}
void MainWindow::refreshProcesses() {
  if (offline)
    return;
  processSelect->clear();
  for (auto entry : QDir("/proc").entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
    bool ok;
    int pid = entry.toInt(&ok);
    if (!ok || pid <= 0)
      continue;
    struct stat st{};
    QString path = "/proc/" + entry;
    if (stat(QFile::encodeName(path).constData(), &st) != 0 || st.st_uid != getuid())
      continue;
    QString name = readText(path + "/comm");
    if (!name.isEmpty())
      processSelect->addItem(name + " · " + entry, pid);
  }
  notify("Lista de processos atualizada");
}
QWidget *MainWindow::displays() {
  auto *p = page("Telas");
  auto *l = qobject_cast<QVBoxLayout *>(p->layout());
  auto *info = new QGroupBox("Telas ligadas");
  auto *il = new QVBoxLayout(info);
  for (auto *s : QGuiApplication::screens())
    il->addWidget(label(QString("%1 · %2 × %3 · %4 Hz · escala %5")
                            .arg(s->name())
                            .arg(s->size().width())
                            .arg(s->size().height())
                            .arg(s->refreshRate(), 0, 'f', 2)
                            .arg(s->devicePixelRatio(), 0, 'f', 2)));
  l->addWidget(info);
  auto *controls = new QGroupBox("Resolução e taxa de atualização");
  auto *form = new QFormLayout(controls);
  displayChoice = new QComboBox;
  modeChoice = new QComboBox;
  auto *refresh = button("Consultar modos da tela");
  auto *apply = button("Aplicar (volta em 15 s se não confirmar)");
  displayInfo = label("X11: xrandr. KDE Wayland: kscreen-doctor. Outros compositores: "
                      "use as configurações de tela do ambiente.");
  form->addRow(refresh);
  form->addRow("Saída", displayChoice);
  form->addRow("Modo", modeChoice);
  form->addRow(apply);
  form->addRow(displayInfo);
  l->addWidget(controls);
  buildDisplayExtras(l);
  l->addStretch();
  connect(refresh, &QPushButton::clicked, this, &MainWindow::refreshDisplays);
  connect(apply, &QPushButton::clicked, this, &MainWindow::applyDisplay);
  connect(displayChoice, qOverload<int>(&QComboBox::currentIndexChanged), this, [this](int idx) {
    modeChoice->clear();
    if (idx < 0 || idx >= displayOutputs.size())
      return;
    auto modes = displayOutputs[idx].toObject()["modes"].toArray();
    for (auto v : modes) {
      auto m = v.toObject();
      modeChoice->addItem(m["label"].toString(), m);
      if (m["current"].toBool())
        modeChoice->setCurrentIndex(modeChoice->count() - 1);
    }
  });
  if (offline) {
    refresh->setEnabled(false);
    apply->setEnabled(false);
  } else
    QTimer::singleShot(1500, this, &MainWindow::refreshDisplays);
  return p;
}
void MainWindow::refreshDisplays() {
  if (offline || displayBusy)
    return;
  bool wayland = QGuiApplication::platformName().startsWith("wayland");
  QString exe = wayland ? "kscreen-doctor" : "xrandr";
  if (wayland &&
      !qEnvironmentVariable("XDG_CURRENT_DESKTOP").contains("KDE", Qt::CaseInsensitive)) {
    notify("Compositor sem backend de modos nesta versão");
    return;
  }
  if (QStandardPaths::findExecutable(exe).isEmpty()) {
    notify("Ferramenta indisponível", exe);
    return;
  }
  auto *query = new QProcess(this);
  displayBusy = true;
  connect(query, &QProcess::errorOccurred, this, [this, query](QProcess::ProcessError e) {
    if (e == QProcess::FailedToStart) {
      displayBusy = false;
      notify("Falha na consulta de telas", query->errorString());
      query->deleteLater();
    }
  });
  connect(query, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this,
          [this, query, wayland](int code, QProcess::ExitStatus s) {
            displayBusy = false;
            QByteArray data = query->readAllStandardOutput();
            QString err = QString::fromUtf8(query->readAllStandardError());
            query->deleteLater();
            if (code != 0 || s != QProcess::NormalExit) {
              notify("Falha na consulta de telas", err);
              return;
            }
            displayOutputs = {};
            if (wayland) {
              auto root = QJsonDocument::fromJson(data).object();
              for (auto v : root["outputs"].toArray()) {
                auto o = v.toObject();
                if (!o["connected"].toBool() || !o["enabled"].toBool())
                  continue;
                QJsonArray modes;
                QString current = o["currentModeId"].toString();
                for (auto mv : o["modes"].toArray()) {
                  auto m = mv.toObject(), size = m["size"].toObject();
                  QString id = m["id"].toString();
                  modes.append(
                      QJsonObject{{"id", id},
                                  {"label", QString("%1 × %2 · %3 Hz")
                                                .arg(size["width"].toInt())
                                                .arg(size["height"].toInt())
                                                .arg(m["refreshRate"].toDouble(), 0, 'f', 2)},
                                  {"current", id == current}});
                }
                // Estado atual exposto pelo libkscreen (chaves ausentes ficam indefinidas).
                displayOutputs.append(QJsonObject{{"name", o["name"]},
                                                  {"id", o["id"]},
                                                  {"backend", "kscreen-doctor"},
                                                  {"modes", modes},
                                                  {"rotation", o["rotation"]},
                                                  {"scale", o["scale"]},
                                                  {"primary", o["priority"].toInt() == 1},
                                                  {"vrrPolicy", o["vrrPolicy"]},
                                                  {"hdr", o["hdr"]},
                                                  {"iccProfile", o["iccProfilePath"]}});
              }
            } else {
              QJsonObject output;
              QJsonArray modes;
              auto flush = [&] {
                if (!output.isEmpty()) {
                  output["modes"] = modes;
                  displayOutputs.append(output);
                }
                output = {};
                modes = {};
              };
              for (auto line : QString::fromUtf8(data).split('\n')) {
                if (!line.startsWith(' ')) {
                  flush();
                  auto parts = line.split(' ', Qt::SkipEmptyParts);
                  if (parts.size() > 1 && parts[1] == "connected") {
                    // ex.: DP-1 connected primary 1920x1080+0+0 left (normal left inverted right ...)
                    QString rotation = "normal";
                    for (int i = 2; i + 1 < parts.size(); ++i)
                      if (QRegularExpression("^[0-9]+x[0-9]+\\+").match(parts[i]).hasMatch()) {
                        if (QStringList{"normal", "left", "inverted", "right"}.contains(parts[i + 1])) rotation = parts[i + 1];
                        break;
                      }
                    output = {{"name", parts[0]}, {"backend", "xrandr"}, {"primary", parts.contains("primary")}, {"rotation", rotation}};
                  }
                } else if (!output.isEmpty()) {
                  auto parts = line.trimmed().split(QRegularExpression("\\s+"), Qt::SkipEmptyParts);
                  if (parts.size() > 1 &&
                      QRegularExpression("^[0-9]+x[0-9]+$").match(parts[0]).hasMatch()) {
                    for (int i = 1; i < parts.size(); ++i) {
                      QString rate = parts[i];
                      bool current = rate.contains('*');
                      rate.remove('*');
                      rate.remove('+');
                      bool valid;
                      rate.toDouble(&valid);
                      if (valid)
                        modes.append(QJsonObject{{"id", parts[0]},
                                                 {"rate", rate},
                                                 {"label", parts[0] + " · " + rate + " Hz"},
                                                 {"current", current}});
                    }
                  }
                }
              }
              flush();
            }
            displayChoice->clear();
            for (auto v : displayOutputs)
              displayChoice->addItem(v.toObject()["name"].toString());
            if (displayOutputs.isEmpty())
              notify("Nenhuma saída ativa consultável");
            else
              displayInfo->setText("Modos consultados. Alterações exigem "
                                   "confirmação e revertem em 15 segundos.");
          });
  QTimer::singleShot(5000, query, [query] {
    if (query->state() != QProcess::NotRunning)
      query->kill();
  });
  query->start(exe, wayland ? QStringList{"-j"} : QStringList{"--query"});
}
void MainWindow::applyDisplay() {
  if (offline || displayBusy || displayChoice->currentIndex() < 0)
    return;
  auto o = displayOutputs[displayChoice->currentIndex()].toObject();
  auto mode = modeChoice->currentData().toJsonObject();
  if (mode.isEmpty())
    return;
  QJsonObject old;
  for (auto v : o["modes"].toArray())
    if (v.toObject()["current"].toBool())
      old = v.toObject();
  if (old.isEmpty()) {
    notify("Modo atual desconhecido; alteração recusada para permitir reversão");
    return;
  }
  QString exe = o["backend"].toString();
  auto arguments = [o, exe](QJsonObject m) {
    return exe == "xrandr"
               ? QStringList{"--output", o["name"].toString(), "--mode", m["id"].toString(),
                             "--rate",   m["rate"].toString()}
               : QStringList{"output." + QString::number(o["id"].toInt()) + ".mode." +
                             m["id"].toString()};
  };
  QStringList revert = arguments(old);
  displayBusy = true;
  auto *change = new QProcess(this);
  auto rollback = [this, exe, revert] {
    auto *restore = new QProcess(this);
    connect(restore, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this,
            [this, restore](int code, QProcess::ExitStatus s) {
              displayBusy = false;
              notify(code == 0 && s == QProcess::NormalExit ? "Modo anterior restaurado"
                                                            : "Falha ao restaurar modo",
                     QString::fromUtf8(restore->readAllStandardError()));
              restore->deleteLater();
              refreshDisplays();
            });
    connect(restore, &QProcess::errorOccurred, this, [this, restore](QProcess::ProcessError e) {
      if (e == QProcess::FailedToStart) {
        displayBusy = false;
        notify("Falha ao iniciar restauração", restore->errorString());
        restore->deleteLater();
      }
    });
    QTimer::singleShot(5000, restore, [restore] {
      if (restore->state() != QProcess::NotRunning)
        restore->kill();
    });
    restore->start(exe, revert);
  };
  connect(change, &QProcess::errorOccurred, this, [this, change](QProcess::ProcessError e) {
    if (e == QProcess::FailedToStart) {
      displayBusy = false;
      notify("Falha ao iniciar alteração", change->errorString());
      change->deleteLater();
    }
  });
  connect(change, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this,
          [this, change, rollback](int code, QProcess::ExitStatus s) {
            QString error = QString::fromUtf8(change->readAllStandardError());
            change->deleteLater();
            if (code != 0 || s != QProcess::NormalExit) {
              notify("Falha ao aplicar modo", error);
              rollback();
              return;
            }
            QMessageBox confirm(QMessageBox::Question, "Confirmar modo",
                                "Manter este modo? Reversão automática em 15 segundos.",
                                QMessageBox::Yes | QMessageBox::No, this);
            confirm.setDefaultButton(QMessageBox::No);
            QTimer::singleShot(15000, &confirm, &QDialog::reject);
            if (confirm.exec() == QMessageBox::Yes) {
              displayBusy = false;
              notify("Modo de tela confirmado");
              refreshDisplays();
            } else
              rollback();
          });
  QTimer::singleShot(5000, change, [change] {
    if (change->state() != QProcess::NotRunning)
      change->kill();
  });
  change->start(exe, arguments(mode));
}

void MainWindow::previewScrollBottom() {
  if (!offline) return;
  QWidget *current = pages->currentWidget();
  if (auto *tabs = qobject_cast<QTabWidget *>(current)) current = tabs->currentWidget();
  if (auto *scroll = qobject_cast<QScrollArea *>(current)) {
    scroll->verticalScrollBar()->setValue(scroll->verticalScrollBar()->maximum());
    QApplication::processEvents();
  }
}
bool MainWindow::checkInterface() {
  auto failed = [](int step) { std::fprintf(stderr, "checkInterface: etapa %d\n", step); return false; };
  for (auto file : {":/assets/gpu-pro.png", ":/LICENSE", ":/NOTICE", ":/docs/licenses/LGPL-3.0.txt", ":/docs/licenses/GPL-3.0.txt", ":/docs/AVISO-DE-RESPONSABILIDADE.md"})
    if (!QFileInfo::exists(file)) return failed(1);
  // 12 páginas, com os índices de sempre, e um botão para cada.
  if (!offline || pages->count() != 12 || navigation.size() != 12 || gpuTabs->count() != 2 || benchmarkTabs->count() != 5 || !centralTabs || centralTabs->count() != 2) return failed(2);
  resize(980, 700); pages->setCurrentIndex(2); QApplication::processEvents();
  auto *hudTabs = qobject_cast<QTabWidget *>(pages->currentWidget());
  if (!hudTabs || hudTabs->count() != 3) return failed(3);
  hudTabs->setCurrentIndex(2); QApplication::processEvents();
  auto *scroll = qobject_cast<QScrollArea *>(hudTabs->currentWidget());
  if (!scroll || scroll->verticalScrollBar()->maximum() <= 0) return failed(4);
  previewScrollBottom();
  QPoint bottom = processTable->mapTo(scroll->viewport(), QPoint(0, processTable->height() - 1));
  if (bottom.y() >= scroll->viewport()->height() || bottom.y() < 0) return failed(5);
  for (int i = 0; i < pages->count(); ++i) { pages->setCurrentIndex(i); QApplication::processEvents(); }
  for (int i = 0; i < benchmarkTabs->count(); ++i) {
    pages->setCurrentIndex(5); benchmarkTabs->setCurrentIndex(i); QApplication::processEvents();
    if (!qobject_cast<QScrollArea *>(benchmarkTabs->currentWidget())) return failed(6);
  }
  resize(1240,900); pages->setCurrentIndex(0); gpuTabs->setCurrentIndex(1);
  QApplication::processEvents(); adaptSpecs(); QApplication::processEvents();
  auto *specScroll = qobject_cast<QScrollArea *>(gpuTabs->currentWidget());
  if (!specScroll || specScroll->verticalScrollBar()->maximum()>1) return failed(7);
  return true;
}

void MainWindow::benchmarkCheck(QString path) {
  if (offline) return;
  benchmarkCheckFile = QFileInfo(path).absoluteFilePath();
  auto *ready = new QTimer(this); ready->setInterval(250);
  auto tries = std::make_shared<int>(0);
  connect(ready, &QTimer::timeout, this, [this, ready, tries] {
    if (++*tries > 40) { ready->stop(); QCoreApplication::exit(6); return; }
    if (gpus.isEmpty()) return;
    ready->stop(); ready->deleteLater(); pages->setCurrentIndex(5); benchmarkTabs->setCurrentIndex(1);
    startGraphics("graphics", "Vulkan", 1280, 720, 6);
  }); ready->start();
}

void MainWindow::showFromTray() {
  if(isMinimized())setWindowState(windowState() & ~Qt::WindowMinimized);
  show();raise();activateWindow();
}
void MainWindow::updateBranding(QColor accent) {
  if(brandingAccent==accent)return;
  brandingAccent=accent;
  auto art=Branding::windowIcon(accent);setWindowIcon(art);QApplication::setWindowIcon(art);
  trayFrames.clear();
  for(int i=0;i<12;++i)trayFrames.append(Branding::trayIcon(accent,.5+.4*std::sin(i*6.283185307/12)));
  trayFrame=0;if(tray)tray->setIcon(trayFrames.first());
}
void MainWindow::setupTray() {
  tray = new QSystemTrayIcon(Branding::trayIcon(QColor("#76b900")), this);
  tray->setToolTip(APP_NAME " · Monitoramento MultiGPU");
  auto *menu = new QMenu(this);
  auto *open = menu->addAction("Mostrar " APP_NAME);
  connect(open, &QAction::triggered, this, &MainWindow::showFromTray);
  auto *hideAction = menu->addAction("Ocultar na bandeja");
  connect(hideAction, &QAction::triggered, this, [this] { if (QSystemTrayIcon::isSystemTrayAvailable()) hide(); });
  trayMotion=menu->addAction("Animar neon do ícone GP");trayMotion->setCheckable(true);
  trayMotion->setChecked(offline || QSettings().value("appearance/trayNeon",true).toBool());
  trayAnimationTimer.setInterval(200);
  connect(&trayAnimationTimer,&QTimer::timeout,this,[this] {
    if(!tray->isVisible() || trayFrames.isEmpty())return;
    trayFrame=(trayFrame+1)%trayFrames.size();tray->setIcon(trayFrames[trayFrame]);
  });
  connect(trayMotion,&QAction::toggled,this,[this](bool enabled) {
    if(!offline)QSettings().setValue("appearance/trayNeon",enabled);
    if(enabled && tray->isVisible())trayAnimationTimer.start();else trayAnimationTimer.stop();
    if(!enabled && !trayFrames.isEmpty())tray->setIcon(trayFrames.first());
  });
  connect(menu,&QMenu::aboutToShow,&trayAnimationTimer,&QTimer::stop);
  connect(menu,&QMenu::aboutToHide,this,[this]{if(trayMotion->isChecked() && tray->isVisible())trayAnimationTimer.start();});
  menu->addSeparator(); auto *quit = menu->addAction("Sair do " APP_NAME);
  quit->setObjectName("quitFromTray");
  connect(quit, &QAction::triggered, this, [this] {
    explicitQuit = true;
    const bool accepted = close();
    explicitQuit = false;
    // Closing an already hidden window need not emit lastWindowClosed.
    // Respect closeEvent guards, then explicitly stop the application loop.
    if (accepted) QCoreApplication::quit();
    else showFromTray();
  });
  tray->setContextMenu(menu);
  connect(tray, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason reason) {
    if (reason == QSystemTrayIcon::Trigger || reason == QSystemTrayIcon::DoubleClick) showFromTray();
  });
  if (!offline && QSystemTrayIcon::isSystemTrayAvailable()) {tray->show();if(trayMotion->isChecked())trayAnimationTimer.start();}
}


bool MainWindow::checkInteractions() {
  if(!offline || QApplication::style()->objectName().toLower()!="fusion") return false;
  showMaximized();hide();
  if(!QMetaObject::invokeMethod(this,"activateExistingInstance",Qt::DirectConnection) || !isVisible() || !isMaximized())return false;
  showNormal();
  int packets=0;QJsonObject packet;
  auto connection=connect(this,&MainWindow::configureOverlay,this,[&](QJsonObject p){++packets;packet=p;});
  const int width=hudWidth->value()+20;
  hudWidth->setValue(width);
  hudFrametime->setChecked(true);
  hudFields["cpuUsage"]->setChecked(true);
  hudFields["cpuTemp"]->setChecked(true);
  for(QString key:{"fps","fpsLow","fpsAvg","fpsMax"}) {if(!hudFields.contains(key))return false;hudFields[key]->setChecked(true);}
  for(auto *input:tuningInputs)if(input->isEnabled())return false;
  if(!trialButton->isHidden()||!stopTrial->isHidden()||!gameFramePlot)return false;
  QEventLoop loop;QTimer::singleShot(250,&loop,&QEventLoop::quit);loop.exec();
  disconnect(connection);
  if(packets!=1 || packet["width"].toInt()!=width || !packet["frametimeGraph"].toBool() || !packet["fields"].toArray().contains("cpuTemp")) return false;
  for(QString key:{"fps","fpsLow","fpsAvg","fpsMax"})if(!packet["fields"].toArray().contains(key))return false;
  bool initiallyDisabled=false;
  QTimer::singleShot(0,this,[&]{
    auto *d=findChild<QDialog *>("overclockDisclaimer");
    if(!d)return;
    auto *b=d->findChild<QDialogButtonBox *>();
    initiallyDisabled=b && !b->button(QDialogButtonBox::Ok)->isEnabled();
    d->reject();
  });
  if(confirmOverclock() || !initiallyDisabled || overclockAccepted) return false;
  bool explicitlyEnabled=false;
  QTimer::singleShot(0,this,[&]{
    auto *d=findChild<QDialog *>("overclockDisclaimer");if(!d)return;
    auto *check=d->findChild<QCheckBox *>("acceptOverclockRisk");
    auto *buttons=d->findChild<QDialogButtonBox *>();
    if(check && buttons) {check->setChecked(true);explicitlyEnabled=buttons->button(QDialogButtonBox::Ok)->isEnabled();buttons->button(QDialogButtonBox::Ok)->click();}
    else d->reject();
  });
  return confirmOverclock() && explicitlyEnabled;
}
