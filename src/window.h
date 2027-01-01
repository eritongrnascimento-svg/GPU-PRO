#pragma once
#include "benchmark.h"
#include "codec_suite.h"
#include "repository.h"
#include "service.h"
#include "neon_card.h"
#include <QtWidgets>
class HistoryPlot : public QWidget {
  QList<double> samples;

public:
  using QWidget::QWidget;
  void add(double n) {
    samples << n;
    if (samples.size() > 300)
      samples.removeFirst();
    update();
  }
  void setSamples(const QJsonArray &values) {
    samples.clear(); for(auto v:values) samples.append(v.toDouble()); update();
  }
  QString caption = "Tempo GPU por quadro (ms) · últimas 300 amostras";
  void clear() {
    samples.clear();
    update();
  }

protected:
  void paintEvent(QPaintEvent *) override;
};
class MainWindow : public QMainWindow {
  Q_OBJECT
  bool offline = false, closing = false, testActive = false;
  QThread telemetryThread;
  TelemetryService *service = nullptr;
  QList<Gpu> gpus;
  QJsonObject latest;
  QJsonArray telemetryHistory;
  int selected = 0;
  QComboBox *gpuSelect;
  QLabel *pageTitle = nullptr, *pageHint = nullptr;
  QGridLayout *sensorGrid = nullptr;
  QLabel *missingSensors = nullptr;
  QStringList shownSensors;
  bool sensorsArranged = false;
  static const QStringList &mainSensors() { static const QStringList keys{"usage", "temp", "vram", "power"}; return keys; }
  void arrangeSensors(const QJsonObject &);
  void paintIcons();
  void watchAppearance();
  QStackedWidget *pages;
  QList<QPushButton *> navigation;
  // Notificações & Logs: única aba com mensagens; o log guarda todas as linhas com categoria e
  // é filtrado por busca/categoria (igual à versão Windows).
  QListWidget *notifications;
  QPlainTextEdit *logs;
  QStringList logLines;
  QLineEdit *logSearch = nullptr;
  QComboBox *logCategory = nullptr;
  QListWidget *logMatches = nullptr;
  QWidget *logMatchesBox = nullptr;
  QLabel *logMatchesTitle = nullptr;
  void openLogExcerpt(const QString &line);
  QLabel *logCount = nullptr;
  QTabWidget *centralTabs = nullptr;
  void refreshLogView();

public:
  static QString logCategoryFor(const QString &text, bool notify);

private:
  QLabel *status;
  QMap<QString, QLabel *> values;
  QGridLayout *specGrid = nullptr;
  QWidget *specHost = nullptr, *specContent = nullptr, *specViewport = nullptr;
  QStringList specOrder, arrangedSpecs;
  int specColumns = 0;
  bool specAdaptPending = false;
  QMap<QString, QLabel *> specValues;
  QJsonObject cachedVulkan;
  QTabWidget *gpuTabs = nullptr, *benchmarkTabs = nullptr;
  QMap<QString, NeonCard *> metricCards;
  QTableWidget *processTable;
  QComboBox *processSelect;
  HistoryPlot *gameFramePlot = nullptr;
  QLabel *processInfo;
  QLabel *fpsInfo = nullptr;
  QPushButton *fpsLayerButton = nullptr;
  void refreshFpsLayerButton();
  OverlayConfig overlayConfig;
  QProcess hud;
  QByteArray hudOutput;
  QString hudToken;
  bool hudReady = false;
  int hudFailures = 0;
  QElapsedTimer restartClock;
  QTimer supervise;
  CodecSuite codecSuite;
  std::unique_ptr<Repository> repository;
  struct TestPanel {
    QWidget *root = nullptr;
    HistoryPlot *plot = nullptr;
    QProgressBar *progress = nullptr;
    QLabel *result = nullptr;
    QListWidget *history = nullptr;
    QLabel *preview = nullptr;
    QPushButton *start = nullptr;
    QPushButton *cancel = nullptr;
  };
  QMap<QString, TestPanel> panels;
  QComboBox *graphicsApi, *graphicsResolution, *graphicsDuration;
  QComboBox *bottleneckResolution = nullptr;
  QSize bottleneckTarget{2560, 1440};
  QProcess graphicsProcess;
  QByteArray graphicsOutput;
  std::unique_ptr<QTemporaryDir> graphicsFiles;
  QTimer graphicsWatchdog;
  QString activeKind;
  QString clockCheckFile, benchmarkCheckFile;
  int liveFrameCount = 0;
  QJsonObject graphicsResult;
  QJsonArray bottleneckStages;
  int bottleneckStage = 0;
  // Picos de memória durante a fase alvo do gargalo (VRAM, GTT da AMD e RAM do sistema).
  double bottleneckVramPeak = 0, bottleneckVramTotal = 0, bottleneckGttBase = -1, bottleneckGttPeak = 0, bottleneckRamPeak = 0, bottleneckRamTotal = 0;
  void trackBottleneckMemory();
  void addMemoryVerdict(QJsonObject &r);
  QJsonObject trialBaseline, trialGraphics, trialLease;
  bool trialActive = false, trialRestoring = false, trialCancelled = false;
  QByteArray clockOutput;
  QPushButton *trialButton;
  QPushButton *stopTrial;
  QMap<QString, QJsonObject> sessionTuning;
  QMap<QString, QSpinBox *> tuningInputs;
  QMap<QString, QPushButton *> tuningButtons;
  QMap<QString, QLabel *> tuningLabels;
  QPushButton *automaticFans = nullptr;
  QPushButton *restoreTuningButton = nullptr;
  void buildTuningControls(QVBoxLayout *);
  void refreshTuningControls(const QJsonObject &);
  void applyTuning(QString domain, int value);
  QLabel *coreValue, *memValue, *feedbackInfo;
  QMap<QString, QJsonObject> sessionClocks;
  QCheckBox *hudEnabled, *onlyGame, *profileHud, *profileFilters, *profileFsr;
  QComboBox *layoutChoice, *anchorChoice, *monitorChoice, *filterAA, *profileResolution;
  QSpinBox *hudX, *hudY, *hudWidth, *hudFont, *hudOpacity, *fpsLimit;
  QComboBox *hudMode = nullptr;
  QDoubleSpinBox *sharp;
  QMap<QString, QCheckBox *> hudFields;
  QLineEdit *profileName, *profileExe, *profileArgs;
  QPlainTextEdit *launchText;
  QJsonObject lastResult;
  QString savedProfile;
  QProcess clockProcess;
  QProcess driverTerminal;
  bool driverBusy = false;
  QWidget *driversControls();
  QWidget *systemControls();
  QWidget *dependenciesControls();
  void startNativeTransaction(QStringList,std::function<void(int)>);
  QSlider *coreOffset, *memOffset;
  QLineEdit *coreEntry, *memEntry;
  QPushButton *applyCore, *applyMem;
  QLabel *clockInfo;
  class StabilityChart *stability = nullptr;
  QLabel *stabilityVerdict = nullptr;
  void refreshStability();
  QLabel *helperInfo;
  QComboBox *displayChoice;
  QComboBox *modeChoice;
  QLabel *displayInfo;
  QJsonArray displayOutputs;
  bool displayBusy = false;
  QSystemTrayIcon *tray = nullptr;
  QTimer trayAnimationTimer;
  QList<QIcon> trayFrames;
  QAction *trayMotion = nullptr;
  QColor brandingAccent;
  int trayFrame = 0;
  void updateBranding(QColor accent);
  QCheckBox *keepInTray = nullptr;
  bool explicitQuit = false;
  bool overclockAccepted = false;
  bool confirmOverclock();
  QTimer hudEditTimer;
  QCheckBox *hudFrametime = nullptr;
  QLineEdit *hudLogFile = nullptr;
  void setupTray();
  void showFromTray();
  void adaptSpecs();
  void queueSpecAdapt();
  QWidget *page(QString title);
  QMap<QString,QLabel*> cpuValues;
  QMap<int,NeonCard*> cpuCoreCards;QMap<int,QLabel*> cpuCoreValues;
  QGridLayout *cpuCoresGrid=nullptr;QComboBox *cpuBenchMode=nullptr;
  QSpinBox *cpuBenchThreads=nullptr,*cpuBenchSeconds=nullptr;
  QPushButton *cpuBenchStart=nullptr;QLabel *cpuBenchResult=nullptr;
  QProcess cpuBenchProcess;QByteArray cpuBenchOutput;
  QWidget *cpuPage();void updateCpu(const QJsonObject &);
  // Aba Sobre (projeto, cafezinho via PIX e versículo) e versículo da barra lateral.
  QWidget *aboutPage();
  QLabel *sidebarVerse = nullptr, *aboutVerse = nullptr;
  QPair<QString, QString> verse;
  void showVerse(bool another = false);
  QWidget *dashboard();
  QWidget *scrollPage(QWidget *content);
  QWidget *updatesPage();
  QWidget *preferencesPage();
  QWidget *profiles();
  QWidget *feedbackPage();
  QWidget *videoPage();
  QWidget *suitePage();
  void startSuite();
  void continueSuite(const QJsonObject &);
  void runSuiteCpu(int mode);
  void finishSuite();
  QStringList resultSummary(const QString &kind, const QJsonObject &) const;
  bool suiteActive = false;
  int suiteStage = 0;
  QJsonObject suiteParts;
  QJsonArray suiteCpu;
  QProcess suiteCpuProcess;
  QCheckBox *codecVideo = nullptr, *codecImages = nullptr;
  QWidget *bottleneckPage();
  QWidget *monitor();
  QWidget *displays();
  QWidget *energy();
  QWidget *benchmarks();
  QWidget *specs();
  void setInventory(QList<Gpu>);
  void chooseGpu(int);
  void updateSnapshot(QJsonObject);
  void notify(QString, QString = {});
  void log(QString);
  void applyTheme();
  QString themeAccent() const;
  void saveOverlay();
  void startHud();
  void refreshProcesses();
  void refreshSpecs(bool vulkan = false);
  void saveProfile();
  void launchProfile();
  TestPanel makeTestPanel(QString title, QString kind);
  void runBenchmark();
  void startGraphics(QString kind, QString api, int width, int height, int seconds,
                     int cpuIterations = 0);
  void handleGraphics(QJsonObject);
  void refreshHistories();
  void presentRecord(QString, const QJsonObject &);
  void exportResultImage(QString kind);
  QImage renderReport(QString, const QJsonObject &);
  void generateFeedback();
  void importFeedback();
  void refreshFeedback();
  void startClockTrial();
  void handleClockLine(QByteArray);
  void finishClockTrial();

  void finishTest(QJsonObject);
  void setTesting(bool);
  void refreshDisplays();
  void applyDisplay();
  // 3D & Filtros (src/window_3d.cpp).
  QGridLayout *featureGrid = nullptr;
  QComboBox *gsFilter = nullptr;
  QSpinBox *gsSharpness = nullptr;
  QCheckBox *gsHdr = nullptr, *gsVrr = nullptr, *protonDlss = nullptr, *protonRt = nullptr, *protonHdr = nullptr, *gameMode = nullptr;
  void buildThreeDFeatures(QVBoxLayout *);
  void refreshThreeDFeatures();
  void buildThreeDProfileOptions(QFormLayout *gamescope, QVBoxLayout *proton);
  void applyThreeDProfileOptions(QStringList &env, QStringList &wrapper, QJsonObject &profile);
  void loadThreeDProfileOptions(const QJsonObject &);
  // Ajustes da saída selecionada (src/window_displays.cpp).
  QComboBox *rotationChoice = nullptr, *scaleChoice = nullptr, *vrrChoice = nullptr, *iccChoice = nullptr;
  QCheckBox *hdrToggle = nullptr;
  QPushButton *primaryButton = nullptr;
  QSlider *brightnessSlider = nullptr, *contrastSlider = nullptr;
  QLabel *displayExtraInfo = nullptr;
  QMap<QString, int> ddcDisplays;
  void buildDisplayExtras(QVBoxLayout *);
  void updateDisplayExtras();
  QJsonObject currentDisplay() const;
  void applyDisplayChange(const QString &exe, const QStringList &args, const QStringList &revert, const QString &what, bool confirm);

public:
  Q_INVOKABLE void activateExistingInstance() { showFromTray(); }

  void showSpecsForCapture() {pages->setCurrentIndex(0);gpuTabs->setCurrentIndex(1);}
  explicit MainWindow(bool preview = false);
  ~MainWindow();
  void clockCheck(QString path);
  void benchmarkCheck(QString path);
  bool checkInterface();
  bool checkInteractions();
  void previewScrollBottom();
  bool viewReport(QString path);
  bool exportViewedImage(QString path);
  bool exportViewedFeedback(QString path);
  void previewSubtab(int index) {
    if (offline)
      if (auto *tabs = qobject_cast<QTabWidget *>(pages->currentWidget()))
        tabs->setCurrentIndex(qBound(0, index, tabs->count() - 1));
  }

  void previewPage(int index) {
    if (offline)
      pages->setCurrentIndex(qBound(0, index, pages->count() - 1));
  }
  void previewGpu(int index) {
    if (offline)
      gpuSelect->setCurrentIndex(qBound(0, index, gpuSelect->count() - 1));
  }
signals:
  void selectGpu(int);
  void configureOverlay(QJsonObject);
  void overlayEndpoint(int, QString);
  void trackProcess(int);
  void refreshInventory();

protected:
  void closeEvent(QCloseEvent *) override;
  class Moldura *moldura = nullptr;  // barra e cantos do Gurim OS (só no pacote do Gurim)
  bool eventFilter(QObject *, QEvent *) override;
};
