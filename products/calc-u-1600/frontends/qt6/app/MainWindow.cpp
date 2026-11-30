#include "MainWindow.hpp"

#include "AppPaths.hpp"
#include "AppSettings.hpp"
#include "AudioOutput.hpp"
#include "Ce158PrinterWidget.hpp"
#include "DebugPanel.hpp"
#include "app/KeyLayout/Faceplates.hpp"
#include "app/LcdLayout.hpp"
#include "MediaControls.hpp"
#include "Version.h"
#include "app/SharpChrome.hpp"
#include "app/SharpControlRules.hpp"
#include "app/SharpShellProduct.hpp"
#include "control/ControlState.hpp"
#include "opening/OpenRequest.hpp"
#include "qt6/ChromeStyle.hpp"
#include "qt6/DotMatrixLcd.hpp"
#include "qt6/FaceplateColumn.hpp"
#include "qt6/FaceplateView.hpp"
#include "qt6/FileOpening.hpp"
#include "qt6/MacClipboard.h"
#include "qt6/PanelArea.hpp"
#include "qt6/PaperPanel.hpp"
#include "qt6/ShellSettingsDialog.hpp"
#include "qt6/WindowPlacing.hpp"
#include "shell/Inputs.hpp"
#include "shell/ObjectNames.hpp"
#include "shell/View.hpp"

#include <QAction>
#include <algorithm>
#include <QApplication>
#include <QBoxLayout>
#include <QClipboard>
#include <QCloseEvent>
#include <QDebug>
#include <QDir>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QFormLayout>
#include <QGroupBox>
#include <QGuiApplication>
#include <QInputMethodEvent>
#include <QKeyEvent>
#include <QLabel>
#include <QMenuBar>
#include <QMimeData>
#include <QPushButton>
#include <QTimer>
#include <QUrl>
#include <cstring>
#include <utility>

namespace {
calcu::sessions::Value productEntry(const calcu::sessions::Value& controlState, const char* name) {
    const calcu::sessions::Value* p = controlState.find("product");
    const calcu::sessions::Value* e = p ? p->find(name) : nullptr;
    return e ? *e : calcu::sessions::Value();
}
} // namespace

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
    setWindowTitle(tr("Calc-U-1600"));
    m_controller = std::make_unique<MachineController>(this);
    m_keys = std::make_unique<calcu::qt6::WindowKeys>(*this, host(),
                                                      [this](const std::string& key) { m_faceplate->flashKey(key); });

    // The layout: the faceplate, below it the bar, below it the panel row
    // (where the view rule gives it room, applyView).
    auto* central = new QWidget(this);
    m_faceplate = new calcu::qt6::FaceplateView(cu1600::sharpChrome(), central);
    m_lcd = new calcu::qt6::DotMatrixLcd(cu1600::sharpChrome());
    m_faceplate->setLcd(m_lcd);
    showModel(calcu::machine::ModelId{"PC-1500A"});
    m_faceplate->setObjectName(QStringLiteral("faceplate"));
    m_lcd->setObjectName(QStringLiteral("lcd"));
    setCentralWidget(central);

    bool serialPorts = true;
#ifdef Q_OS_WIN
    serialPorts = false;   // no host links on Windows
#endif
    calcu::qt6::ShellOptions options;
    options.copyScreen = [this] { copyScreen(); };
    options.windowSettings = &AppSettings::settings().file();
    m_shell = new calcu::qt6::Shell(*this, host(), product(), cu1600::settingsSpec(true, serialPorts), std::move(options));
    m_shell->setChrome(cu1600::sharpChrome());
    calcu::qt6::layOutFaceplateColumn(*central, *m_faceplate, *m_shell);
    calcu::qt6::PanelArea* panels = m_shell->panelArea();
    m_panels = panels;
    central->installEventFilter(this);
    // The INSPECTOR always, first, at 2:1 to the paper panel; the
    // CE-158's printer panel last, while its product entry says so.
    m_inspector = new DebugPanel(m_controller.get(), panels);
    m_inspector->setObjectName(QStringLiteral("debugpanel"));
    if (auto* box = qobject_cast<QBoxLayout*>(panels->layout())) box->insertWidget(0, m_inspector, 2);
    m_ce158Printer = new Ce158PrinterWidget(m_controller.get(), panels);
    m_ce158Printer->setObjectName(QStringLiteral("ce158printer"));
    m_ce158Printer->hide();
    if (auto* box = qobject_cast<QBoxLayout*>(panels->layout())) box->addWidget(m_ce158Printer, 1);

    // The pointer on the faceplate: the hit map in the art's
    // pixels, at the art's scale as shown.
    m_shell->setFaceplate(m_faceplate, cu1600::faceplateHitMap(calcu::machine::ModelId{"PC-1500A"}), m_faceplate->geometry());
    // The library's media controls on the bar: the module slots (with Name &
    // Save, as the product declares) and the cassette by the family rule; the
    // disk controls are the product's.
    m_shell->registerMediaControls("cassette", [this](const calcu::sessions::Value&, QWidget* p) -> QWidget* {
        return new TapeControl(*m_controller, *m_shell, p);
    });
    m_disk = new DiskControl(*m_controller, *m_shell, nullptr);
    m_shell->addBarControl(calcu::shell::BarGroup::Media, m_disk);
    m_disk->refresh();

    connect(&host(), &calcu::qt6::SessionHost::topicChanged, this, &MainWindow::onTopic);
    connect(&host(), &calcu::qt6::SessionHost::called, this, [this] {
        if (m_ce158Printer->isVisible()) m_ce158Printer->onFrameTick();
        if (auto* d = m_shell->settingsDialog(); d && d->isVisible()) refreshSerialStatus();
    });
    connect(m_inspector, &DebugPanel::outputSelectionChanged, this, [this] { applyCopyLabel(); });
    // A paused machine shows in the title bar, whoever paused it.
    connect(m_controller.get(), &MachineController::runStateChanged, this, [this] {
        setWindowTitle(m_controller->machinePaused() ? tr("Calc-U-1600 — Paused (debugger)") : tr("Calc-U-1600"));
    });

    // The sink is a child of the window, so it outlives m_controller (and
    // with it the session's audio pump).
    m_audio = new AudioOutput(this);
    // Pay the audio backend's first-start cost right after startup.
    QTimer::singleShot(0, this, [this] { m_controller->attachAudio(m_audio->sink()); });

    // The main window's place and normal size as it was closed.
    calcu::qt6::applyWindowPlace(this, calcu::settings::windowPlace(AppSettings::settings().file(), ""));
    connect(m_shell->panelArea(), &calcu::qt6::PanelArea::paperOwnWindowChanged, this, [this] { applyPanels(); });
    setFocus();
    setAcceptDrops(true);
}

MainWindow::~MainWindow() {
    // ~QWidget clears the focus and so emits focusChanged after this
    // window's members are gone: the keys let go of it first.
    m_keys.reset();
    // The widgets send to the host and read the controller: they go first.
    m_controller->host().stop();
    delete takeCentralWidget();
    m_faceplate = nullptr;
    m_inspector = nullptr;
    m_ce158Printer = nullptr;
    m_disk = nullptr;
    delete m_shell;
    m_shell = nullptr;
    menuBar()->clear();
}

void MainWindow::start() { m_controller->start(); }

void MainWindow::closeEvent(QCloseEvent* event) {
    calcu::settings::setWindowPlace(AppSettings::settings().file(), "", calcu::qt6::windowPlaceOf(this));
    // What a medium still has to save is written when the session closes
    // (MachineController's destructor: AppSession::close()).
    QMainWindow::closeEvent(event);
}

calcu::shell::ShellProduct MainWindow::product() {
    calcu::shell::ShellProduct p = cu1600::shellProduct(APP_VERSION, APP_BUILD_ID, /*withHostFolders=*/true, /*withTrace=*/true);
    p.buildTime = calcuAppBuildTime();
    p.package = APP_PACKAGE;
    for (auto& item : p.items) {
        if (item.id == cu1600::kItemHostDrive) item.act = [this] { mountHostDirectory(); };
        else if (item.id == cu1600::kItemUnmountHostDrive) item.act = [this] { unmountHostDirectory(); };
    }
    return p;
}

void MainWindow::onTopic(const QString& topic) {
    if (calcu::qt6::showFaceplateTopic(topic, host(), *m_faceplate, *m_lcd)) return;
    if (topic == QLatin1String("control-state")) followControlState();
}

// The model's art, its key table and its LCD's layout. The PC-1500 and the
// PC-1500A share the key table and the LCD; their art differs in the name.
void MainWindow::showModel(const calcu::machine::ModelId& model) {
    const QString art = model.value == "PC-1600"    ? QStringLiteral(":/faceplates/pc1600.png")
                        : model.value == "PC-1500" ? QStringLiteral(":/faceplates/pc1500.png")
                                                   : QStringLiteral(":/faceplates/pc1500A.png");
    m_faceplate->setFaceplate(KeyLayout::layoutFor(model), art);
    m_lcd->setPanel(cu1600::lcd::layoutFor(model));
}

// The control state: the faceplate's art and hit map, the CE-158's printer
// panel and the Unmount item's text from the product entries. The pointer
// takes the art's scale and its origin in the widget (the art is
// letterboxed) and lets the faceplate note every press (which of two keys
// with one name was touched) before the shell takes it.
void MainWindow::followControlState() {
    const calcu::sessions::Value cs = host().value(calcu::control::kControlStateTopic);
    const std::string model = calcu::shell::read::text(cs, "model");
    if (!model.empty() && model != m_model) {
        m_model = model;
        showModel(calcu::machine::ModelId{model});
        m_shell->setFaceplate(m_faceplate, cu1600::faceplateHitMap(calcu::machine::ModelId{model}), m_faceplate->geometry());
    }
    applyView();   // the model's faceplate may have other proportions
    applyPanels();
    m_disk->refresh();
    // Queued after the shell's own rebuild of the menus (it runs first).
    QTimer::singleShot(0, this, [this] { applyCopyLabel(); });
}

// Edit ▸ Copy Screen reads "Copy Log Selection" while text of the INSPECTOR
// is selected; File ▸ Unmount names the folder mounted.
void MainWindow::applyCopyLabel() {
    if (!m_inspector) return;
    const QString copyName = QString::fromStdString(calcu::shell::names::item(calcu::shell::actions::kCopyScreen));
    if (QAction* copy = menuBar()->findChild<QAction*>(copyName))
        copy->setText(m_inspector->selectedOutputText().isEmpty() ? tr("Copy Screen") : tr("Copy Log Selection"));
    const QString unmountName = QString::fromStdString(calcu::shell::names::item(cu1600::kItemUnmountHostDrive));
    if (QAction* unmount = menuBar()->findChild<QAction*>(unmountName)) {
        const std::string dir = calcu::shell::read::text(
            productEntry(host().value(calcu::control::kControlStateTopic), cu1600::kHostDriveFolderEntry), "folder");
        unmount->setText(dir.empty() ? tr("Unmount") : tr("Unmount \"%1\"").arg(QDir(QString::fromStdString(dir)).dirName()));
        unmount->setToolTip(QString::fromStdString(dir));
    }
}

// The two status lines of Serial ports (not settings) and the debug server's
// status with Disconnect (in the Debugger section), added to the
// shell's dialog while it is open.
void MainWindow::refreshSerialStatus() {
    calcu::qt6::ShellSettingsDialog* d = m_shell->settingsDialog();
    if (!d) return;
    for (QGroupBox* box : d->findChildren<QGroupBox*>()) {
        auto* form = qobject_cast<QFormLayout*>(box->layout());
        if (!form) continue;
        auto line = [&](const char* name, const QString& label) {
            auto* l = box->findChild<QLabel*>(QString::fromLatin1(name));
            if (!l) {
                l = new QLabel(box);
                l->setObjectName(QString::fromLatin1(name));
                l->setTextInteractionFlags(Qt::TextSelectableByMouse);
                form->addRow(label, l);
            }
            return l;
        };
        if (box->title() == QLatin1String("Serial ports")) {
            box->setObjectName(QStringLiteral("settings-serial"));   // the scenarios' capture
            const QString rs = m_controller->serialLinkStatus();
            const QString ce = m_controller->ce158SerialLinkStatus();
            const QString rsText = rs.isEmpty() ? tr("(PC-1600 not active)") : AppPaths::displayPath(rs);
            const QString ceText = ce.isEmpty() ? tr("(CE-158 not attached)") : AppPaths::displayPath(ce);
            if (QLabel* l = line("serial-status-rs232c", tr("PC-1600 RS-232C:")); l->text() != rsText) l->setText(rsText);
            if (QLabel* l = line("serial-status-ce158", tr("CE-158 port:")); l->text() != ceText) l->setText(ceText);
        } else if (box->title() == QLatin1String("Debugger")) {
            // The topic c1600.dap and its command.
            QLabel* status = line("debug-status", tr("Status:"));
            const QString text = m_controller->dapStatus();
            if (status->text() != text) status->setText(text);
            auto* disconnect = box->findChild<QPushButton*>(QStringLiteral("debug-disconnect"));
            if (!disconnect) {
                disconnect = new QPushButton(tr("Disconnect"), box);
                disconnect->setObjectName(QStringLiteral("debug-disconnect"));
                disconnect->setToolTip(tr("Drop the attached debugger; the calculator runs on"));
                connect(disconnect, &QPushButton::clicked, m_controller.get(), &MachineController::disconnectDap);
                form->addRow(QString(), disconnect);
            }
            disconnect->setEnabled(m_controller->dapClient());
        }
    }
}

// The picture of the display at its physical size, plus the screen as
// readable text (LcdText::plainText()) when any of it is text -- a text
// editor pastes the text, an image app the dots. While text of the
// INSPECTOR is selected: that text (Copy Log Selection).
void MainWindow::copyScreen() {
    const QString selection = m_inspector ? m_inspector->selectedOutputText() : QString();
    if (!selection.isEmpty()) {
        if (m_clipboardSink) m_clipboardSink(QImage(), selection);
        else QGuiApplication::clipboard()->setText(selection);
        return;
    }
    const GrayImage screen = m_controller->currentScreenImage();
    const QImage image = toQImage(screen);
    if (image.isNull()) return;
    LcdText lcd;
    const QString text = m_controller->lcdText(&lcd) ? QString::fromStdString(lcd.plainText()) : QString();
    if (m_clipboardSink) {
        m_clipboardSink(image, text);
        return;
    }
#ifdef Q_OS_MACOS
    // Qt's QClipboard::setImage() drops the physical size on macOS (see
    // qt6/MacClipboard.h) -- go through Cocoa so a paste lands at the
    // real display's size.
    const double widthPt = screen.width * 72.0 / screen.dpi;
    const double heightPt = screen.height * 72.0 / screen.dpi;
    if (calcu::qt6::macSetClipboardImage(image, widthPt, heightPt, text)) return;
#endif
    auto* mime = new QMimeData;
    mime->setImageData(image);
    if (!text.isEmpty()) mime->setText(text);
    QGuiApplication::clipboard()->setMimeData(mime);
}

QImage MainWindow::screenImage() const { return toQImage(m_controller->currentScreenImage()); }

QImage MainWindow::toQImage(const GrayImage& screen) {
    if (screen.width <= 0 || screen.height <= 0) return {};
    QImage image(screen.width, screen.height, QImage::Format_Grayscale8);
    for (int y = 0; y < screen.height; ++y) {
        std::memcpy(image.scanLine(y), screen.pixels.data() + static_cast<std::size_t>(y) * screen.width,
                    static_cast<std::size_t>(screen.width));
    }
    const int dotsPerMeter = static_cast<int>(screen.pixelsPerMeter());
    image.setDotsPerMeterX(dotsPerMeter);
    image.setDotsPerMeterY(dotsPerMeter);
    return image;
}

// File ▸ Host Drive…: the host directory becomes drive S3: (alias Y:
// without a CE-1600F). The first mount plugs the host drive in, with the
// power cycle every peripheral attach gets; mounting another directory
// while one is mounted is a live media swap.
void MainWindow::mountHostDirectory() {
    const QString dir = m_shell->choosers().folder(this, tr("Host Drive (S3:)"), m_shell->startFolder("host-drive"));
    if (dir.isEmpty()) return;
    host().send(calcu::shell::commands::kRememberFolder,
                calcu::sessions::Value::object({{"kind", "host-drive"}, {"folder", dir.toStdString()}}));
    m_shell->sendChecked(cu1600::commands::kMountHostDrive, calcu::sessions::Value::object({{"dir", dir.toStdString()}}));
}

void MainWindow::unmountHostDirectory() {
    m_shell->sendChecked(cu1600::commands::kMountHostDrive, calcu::sessions::Value::object({{"dir", ""}}));
}

// ── Host keys and the SHIFT tap (library/qt6/WindowKeys) ───────────────

void MainWindow::keyPressEvent(QKeyEvent* event) {
    if (!m_keys || !m_keys->press(*event)) QWidget::keyPressEvent(event);
}

void MainWindow::inputMethodEvent(QInputMethodEvent* event) {
    if (m_keys) m_keys->inputMethod(*event);
}

QVariant MainWindow::inputMethodQuery(Qt::InputMethodQuery query) const {
    const QWidget* lcd = m_faceplate ? m_faceplate->lcd() : nullptr;
    if (const auto answer = m_keys ? m_keys->inputMethodQuery(query, lcd) : std::nullopt) return *answer;
    return QMainWindow::inputMethodQuery(query);
}

void MainWindow::keyReleaseEvent(QKeyEvent* event) {
    if (!m_keys || !m_keys->release(*event)) QWidget::keyReleaseEvent(event);
}

void MainWindow::changeEvent(QEvent* event) {
    if (m_keys) m_keys->changed(*event);   // none yet while the window is made, none while it goes
    QMainWindow::changeEvent(event);
}

bool MainWindow::panelsShown() const { return m_panels && !m_panels->isHidden(); }

void MainWindow::applyView() {
    QWidget* central = centralWidget();
    if (!central || !m_panels || !m_faceplate) return;
    const calcu::shell::ChromeSizes& s = cu1600::sharpChrome().sizes;
    calcu::shell::ViewInputs in = calcu::qt6::faceplateColumnInputs(*central, *m_faceplate, *m_shell, s);
    in.debuggerMinWidth = s.debuggerMinWidth;
    in.debuggerMinHeight = s.debuggerMinHeight;
    const calcu::shell::View v = calcu::shell::view(in);
    // The panels have a row of their own only below the faceplate.
    m_panels->setVisible(v.side == calcu::shell::ViewSide::Below && v.panelsFit);
    if (v.debuggerFits != m_debuggerFits) {
        m_debuggerFits = v.debuggerFits;
        applyPanels();
    }
    calcu::qt6::fitBarToFaceplate(*m_shell, *m_faceplate, *central);
}

void MainWindow::applyPanels() {
    if (!m_panels || !m_inspector || !m_ce158Printer) return;
    const calcu::sessions::Value cs = host().value(calcu::control::kControlStateTopic);
    std::string paperOwner;
    for (const auto& p : calcu::shell::read::elements(cs, "panels"))
        if (calcu::shell::read::text(p, "kind") == "paper")
            if (const calcu::sessions::Value* o = p.find("owner")) paperOwner = calcu::shell::read::text(*o, "peripheral");
    const bool printer = calcu::shell::read::flag(productEntry(cs, cu1600::kCe158PrinterPanelEntry), "shown");
    // The paper in its own window is never in the row: the INSPECTOR takes it.
    const bool paper = !m_shell->panelArea()->paperOwnWindow() && (m_debuggerFits || !paperOwner.empty());
    m_panels->setShown("paper", paper);
    m_ce158Printer->setVisible(printer);
    m_inspector->setVisible(m_debuggerFits || !(paper || printer));
}

bool MainWindow::eventFilter(QObject* watched, QEvent* event) {
    if (watched == centralWidget() && event->type() == QEvent::Resize) applyView();
    return QMainWindow::eventFilter(watched, event);
}

// ── Drag and drop, opening a file ──────────────────────────────────────

// One file, of a name and size the session would take; the drop itself
// goes through all of the session's checks, accepted and opened after the
// drop handler (library/qt6/FileOpening). More than one file is not taken.
void MainWindow::dragEnterEvent(QDragEnterEvent* event) { calcu::qt6::dragEnter(event, host()); }

void MainWindow::dragMoveEvent(QDragMoveEvent* event) { calcu::qt6::dragMove(event); }

void MainWindow::dropEvent(QDropEvent* event) {
    calcu::qt6::drop(event, this, [this](const QString& path) { openFile(path, calcu::opening::Way::Drop); });
}

void MainWindow::openFile(const QString& path, calcu::opening::Way way) {
    // The window raised for every way but the start; read up to the
    // way's limit (1 MiB but for the file dialogs); a refusal is the
    // session's notice already.
    calcu::qt6::openFile(*this, host(), path, way, m_controller->app().libraryParts().open().setup().maxBytes);
}
