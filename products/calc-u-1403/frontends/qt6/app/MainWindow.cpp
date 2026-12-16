#include "MainWindow.hpp"

#include "AppPaths.hpp"
#include "Version.h"
#include "Chrome1403.hpp"
#include "Faceplate1403Layout.hpp"
#include "LcdLayout1403.hpp"
#include "Machine/Catalogue1403.hpp"
#include "ShellProduct1403.hpp"
#include "control/ControlState.hpp"
#include "machine/PiezoSampler.hpp"
#include "qt6/AudioOutput.hpp"
#include "qt6/DapHost.hpp"
#include "qt6/DotMatrixLcd.hpp"
#include "qt6/FaceplateColumn.hpp"
#include "qt6/FaceplateView.hpp"
#include "qt6/FileOpening.hpp"
#include "qt6/InspectorPanel.hpp"
#include "qt6/PanelArea.hpp"
#include "qt6/ShellSettingsDialog.hpp"
#include "qt6/WindowPlacing.hpp"
#include "settings/WindowPlace.hpp"
#include "shell/Inputs.hpp"
#include "shell/View.hpp"

#include <QCloseEvent>
#include <QMenuBar>

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
    setWindowTitle(tr("Calc-U-1403"));
    m_controller = std::make_unique<MachineController>(this);
    m_keys = std::make_unique<calcu::qt6::WindowKeys>(*this, host(),
                                                      [this](const std::string& key) { m_faceplate->flashKey(key); });

    // The layout: the faceplate, below it the bar, below it the panel area
    // (where the view rule gives it room, applyView). The PC-1403H's art
    // until the control state names the running model (followControlState).
    const calcu::machine::ModelId model{c1403::kPc1403H};
    auto* central = new QWidget(this);
    const calcu::shell::Chrome& chrome = c1403::chrome1403();
    m_faceplate = new calcu::qt6::FaceplateView(chrome, central);
    m_lcd = new calcu::qt6::DotMatrixLcd(chrome);
    m_faceplate->setLcd(m_lcd);
    showModel(model);
    m_model = model.value;
    m_faceplate->setObjectName(QStringLiteral("faceplate"));
    m_lcd->setObjectName(QStringLiteral("lcd"));
    setCentralWidget(central);

    m_shell = new calcu::qt6::Shell(*this, host(), product(), c1403::settingsSpec(true));
    m_shell->setChrome(chrome);
    calcu::qt6::layOutFaceplateColumn(*central, *m_faceplate, *m_shell);
    m_panels = m_shell->panelArea();
    // The INSPECTOR first, at 2:1 to the paper panel, as on Calc-U-1600:
    // the library's panel, its pills the machine's views.
    m_inspector = new calcu::qt6::InspectorPanel(chrome, host(), QStringLiteral("inspector"), m_panels);
    m_panels->insertPanel(m_inspector, 0, 2);
    connect(m_panels, &calcu::qt6::PanelArea::paperOwnWindowChanged, this, [this] { applyView(); });
    central->installEventFilter(this);

    // The pointer on the faceplate: the hit map in the art's units, at the
    // art's scale and origin as shown (the art is letterboxed).
    m_shell->setFaceplate(m_faceplate, c1403::faceplateHitMap(model), m_faceplate->geometry());

    connect(&host(), &calcu::qt6::SessionHost::topicChanged, this, &MainWindow::onTopic);
    // Settings ▸ Debugger: the DAP server's status and Disconnect, while the dialog is open.
    m_controller->dapHost().showStatusIn(*m_shell);
    // The buzzer; a child of the window, so it outlives m_controller and its session.
    new calcu::qt6::AudioOutput(host(), calcu::machine::PiezoSampler::kDefaultSampleRate, this);

    // The main window's place and normal size as it was closed.
    calcu::qt6::applyWindowPlace(this, calcu::settings::windowPlace(AppPaths::folders().file(), ""));
    setFocus();
    setAcceptDrops(true);
}

MainWindow::~MainWindow() {
    // ~QWidget clears the focus and so emits focusChanged after this
    // window's members are gone: the keys let go of it first.
    m_keys.reset();
    // The widgets send to the host: they go first.
    m_controller->host().stop();
    delete takeCentralWidget();
    m_faceplate = nullptr;
    m_lcd = nullptr;
    m_panels = nullptr;
    m_inspector = nullptr;
    delete m_shell;
    m_shell = nullptr;
    menuBar()->clear();
}

void MainWindow::start() { m_controller->start(); }

void MainWindow::closeEvent(QCloseEvent* event) {
    calcu::settings::setWindowPlace(AppPaths::folders().file(), "", calcu::qt6::windowPlaceOf(this));
    QMainWindow::closeEvent(event);
}

calcu::shell::ShellProduct MainWindow::product() {
    calcu::shell::ShellProduct p = c1403::shellProduct(APP_VERSION, APP_BUILD_ID);
    p.buildTime = calcuAppBuildTime();
    p.package = APP_PACKAGE;
    return p;
}

void MainWindow::onTopic(const QString& topic) {
    if (calcu::qt6::showFaceplateTopic(topic, host(), *m_faceplate, *m_lcd)) return;
    if (topic == QLatin1String("control-state")) followControlState();
}

// The model's art, with its layout group's key table, LCD and POWER
// switch overlay.
void MainWindow::showModel(const calcu::machine::ModelId& model) {
    const QString art = QStringLiteral(":/faceplates/") + QString::fromLatin1(c1403::faceplateArt(model));
    m_faceplate->setFaceplate(*c1403::faceplateLayout(model), art);
    m_lcd->setPanel(*c1403::lcd::layoutFor(model), QStringLiteral(":/faceplates/"));
}

// The control state: the running model's art, and the panels it lists.
void MainWindow::followControlState() {
    const calcu::sessions::Value cs = host().value(calcu::control::kControlStateTopic);
    const std::string model = calcu::shell::read::text(cs, "model");
    if (!model.empty() && model != m_model) {
        m_model = model;
        showModel(calcu::machine::ModelId{model});
        // The pointer follows the art: the PC-1360's keys are not the PC-140x's.
        m_shell->setFaceplate(m_faceplate, c1403::faceplateHitMap(calcu::machine::ModelId{model}), m_faceplate->geometry());
    }
    m_panelsToShow = !calcu::shell::read::elements(cs, "panels").empty();
    m_paperOwned = calcu::shell::paperOwned(cs);
    applyView();
}

bool MainWindow::panelsShown() const { return m_panels && !m_panels->isHidden(); }

void MainWindow::applyView() {
    QWidget* central = centralWidget();
    if (!central || !m_panels || !m_faceplate || !m_shell) return;
    const calcu::shell::ChromeSizes& s = c1403::chrome1403().sizes;
    calcu::shell::ViewInputs in = calcu::qt6::faceplateColumnInputs(*central, *m_faceplate, *m_shell, s);
    in.faceplateUsableWidth = s.faceplateUsableWidth;
    in.debuggerMinWidth = s.debuggerMinWidth;
    in.debuggerMinHeight = s.debuggerMinHeight;
    in.panelsToShow = m_panelsToShow;
    const calcu::shell::View v = calcu::shell::view(in);
    // The library's panel row: the paper beside the INSPECTOR where the
    // debugger fits, narrower one of them.
    const calcu::shell::PanelRow row = calcu::shell::panelRow(v, {m_paperOwned, m_panels->paperOwnWindow(), false});
    m_panels->setVisible(in.panelsToShow && row.room);
    m_panels->setShown("paper", row.paper);
    m_inspector->setVisible(row.inspector);
    calcu::qt6::fitBarToFaceplate(*m_shell, *m_faceplate, *central);
}

bool MainWindow::eventFilter(QObject* watched, QEvent* event) {
    if (watched == centralWidget() && event->type() == QEvent::Resize) applyView();
    return QMainWindow::eventFilter(watched, event);
}

// ── Host keys and the SHIFT tap (library/qt6/WindowKeys) ───────────────

void MainWindow::keyPressEvent(QKeyEvent* event) {
    if (!m_keys || !m_keys->press(*event)) QWidget::keyPressEvent(event);
}

void MainWindow::keyReleaseEvent(QKeyEvent* event) {
    if (!m_keys || !m_keys->release(*event)) QWidget::keyReleaseEvent(event);
}

void MainWindow::inputMethodEvent(QInputMethodEvent* event) {
    if (m_keys) m_keys->inputMethod(*event);
}

QVariant MainWindow::inputMethodQuery(Qt::InputMethodQuery query) const {
    if (const auto answer = m_keys ? m_keys->inputMethodQuery(query, m_lcd) : std::nullopt) return *answer;
    return QMainWindow::inputMethodQuery(query);
}

void MainWindow::changeEvent(QEvent* event) {
    if (m_keys) m_keys->changed(*event);   // none yet while the window is made, none while it goes
    QMainWindow::changeEvent(event);
}

// ── Drag and drop, opening a file ──────────────────────────────────────

// One file, of a name and size the session would take; the drop itself goes
// through all of the session's checks (library/qt6/FileOpening).
void MainWindow::dragEnterEvent(QDragEnterEvent* event) { calcu::qt6::dragEnter(event, host()); }

void MainWindow::dragMoveEvent(QDragMoveEvent* event) { calcu::qt6::dragMove(event); }

void MainWindow::dropEvent(QDropEvent* event) {
    calcu::qt6::drop(event, this, [this](const QString& path) { openFile(path, calcu::opening::Way::Drop); });
}

void MainWindow::openFile(const QString& path, calcu::opening::Way way) {
    calcu::qt6::openFile(*this, host(), path, way, m_controller->app().libraryParts().open().setup().maxBytes);
}
