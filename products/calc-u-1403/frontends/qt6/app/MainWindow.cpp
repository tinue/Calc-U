#include "MainWindow.hpp"

#include "AppPaths.hpp"
#include "Version.h"
#include "Chrome1403.hpp"
#include "Faceplate1403Layout.hpp"
#include "LcdLayout1403.hpp"
#include "ShellProduct1403.hpp"
#include "control/ControlState.hpp"
#include "qt6/DotMatrixLcd.hpp"
#include "qt6/FaceplateView.hpp"
#include "qt6/FileOpening.hpp"
#include "qt6/PanelArea.hpp"
#include "qt6/WindowPlacing.hpp"
#include "settings/WindowPlace.hpp"
#include "shell/Inputs.hpp"
#include "shell/View.hpp"
#include "typing/TypingTopics.hpp"

#include <QApplication>
#include <QBoxLayout>
#include <QCloseEvent>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QInputMethodEvent>
#include <QKeyEvent>
#include <QMenuBar>
#include <QVBoxLayout>
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

namespace {
const calcu::machine::ModelId kPc1403H{"PC-1403H"};
} // namespace

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
    setWindowTitle(tr("Calc-U-1403"));
    setFocusPolicy(Qt::StrongFocus);
    // Take part in input-method composition, or dead keys never compose:
    // a composed character comes as inputMethodEvent()'s commit string.
    setAttribute(Qt::WA_InputMethodEnabled);

    m_controller = std::make_unique<MachineController>(this);

    // The layout: the faceplate, below it the bar, below it the panel area
    // (where the view rule gives it room, applyView). The PC-1403H is the
    // one model a GUI draws (the app part's hostDraws).
    auto* central = new QWidget(this);
    const calcu::shell::Chrome& chrome = c1403::chrome1403();
    m_faceplate = new calcu::qt6::FaceplateView(chrome, central);
    m_lcd = new calcu::qt6::DotMatrixLcd(chrome);
    m_faceplate->setLcd(m_lcd);
    m_faceplate->setFaceplate(*c1403::faceplateLayout(kPc1403H), QStringLiteral(":/faceplates/pc1403h.png"));
    m_lcd->setPanel(*c1403::lcd::layoutFor(kPc1403H));
    m_faceplate->setObjectName(QStringLiteral("faceplate"));
    m_lcd->setObjectName(QStringLiteral("lcd"));
    setCentralWidget(central);

    m_shell = new calcu::qt6::Shell(*this, host(), product(), c1403::settingsSpec(true));
    m_shell->setChrome(chrome);
    auto* layout = new QVBoxLayout(central);
    layout->setContentsMargins(6, 6, 6, 4);
    layout->setSpacing(4);
    // The faceplate keeps its height for its width (stretch 0); the room
    // below goes to the panel area, else stays empty below the bar.
    layout->addWidget(m_faceplate, 0);
    layout->addWidget(m_shell->romsMissingView(), 0);
    layout->addLayout(m_shell->centredBarRow(), 0);
    connect(m_faceplate, &calcu::qt6::FaceplateView::artChanged, this, &MainWindow::fitBar);
    m_panels = m_shell->panelArea();
    m_panels->setParent(central);
    layout->addWidget(m_panels, 1);
    layout->addStretch(0);
    central->installEventFilter(this);

    // The pointer on the faceplate: the hit map in the art's units, at the
    // art's scale and origin as shown (the art is letterboxed).
    m_shell->setFaceplate(m_faceplate, c1403::faceplateHitMap(kPc1403H), m_faceplate->geometry());

    connect(&host(), &calcu::qt6::SessionHost::topicChanged, this, &MainWindow::onTopic);
    // A key held while focus moves to another widget (a combo box, a
    // dialog) releases there, not here: let go of it now instead.
    m_focusChanged = connect(qApp, &QApplication::focusChanged, this, [this] { releaseHeldKeys(); });

    // The main window's place and normal size as it was closed.
    calcu::qt6::applyWindowPlace(this, calcu::settings::windowPlace(AppPaths::folders().file(), ""));
    setFocus();
    setAcceptDrops(true);
}

MainWindow::~MainWindow() {
    // ~QWidget clears the focus and so emits focusChanged after this
    // window's members (m_hostKeys) are gone: let go of it first.
    disconnect(m_focusChanged);
    // The widgets send to the host: they go first.
    m_controller->host().stop();
    delete takeCentralWidget();
    m_faceplate = nullptr;
    m_lcd = nullptr;
    m_panels = nullptr;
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
    if (topic == QLatin1String("display")) {
        if (const auto* d = m_controller->display()) m_lcd->setOutput(*d);
    } else if (topic == QLatin1String("held-keys")) {
        const auto* h = m_controller->state<calcu::typing::HeldKeys>(calcu::typing::kHeldKeysTopic);
        std::vector<std::string> keys;
        if (h)
            for (const auto& k : h->live) keys.push_back(k.value);
        m_faceplate->setHeldKeys(std::move(keys));
    } else if (topic == QLatin1String("control-state")) {
        applyView();   // the panels the control state lists
    }
}

bool MainWindow::panelsShown() const { return m_panels && !m_panels->isHidden(); }

void MainWindow::applyView() {
    QWidget* central = centralWidget();
    if (!central || !m_panels || !m_faceplate || !m_shell) return;
    const calcu::shell::ChromeSizes& s = c1403::chrome1403().sizes;
    const QMargins margins = central->layout()->contentsMargins();
    const int spacing = central->layout()->spacing();
    calcu::shell::ViewInputs in;
    in.width = central->width();
    in.height = central->height();
    const int probe = 1000;
    in.faceplateAspect = static_cast<double>(probe) / std::max(1, m_faceplate->heightForWidth(probe));
    in.fixedWidth = margins.left() + margins.right();
    const int bar = std::max(static_cast<int>(s.barHeight), m_shell->controlBar()->sizeHint().height());
    in.fixedHeight = margins.top() + margins.bottom() + bar + 2 * spacing;
    in.panelsMinWidth = s.panelsMinWidth;
    in.panelsMinHeight = s.panelsMinHeight;
    in.faceplateUsableWidth = s.faceplateUsableWidth;
    in.panelsToShow =
        !calcu::shell::read::elements(host().value(calcu::control::kControlStateTopic), "panels").empty();
    const calcu::shell::View v = calcu::shell::view(in);
    // The panels have a row of their own only below the faceplate.
    m_panels->setVisible(in.panelsToShow && v.side == calcu::shell::ViewSide::Below && v.panelsFit);
    fitBar();
}

void MainWindow::fitBar() {
    if (!m_shell || !m_faceplate || !centralWidget()) return;
    const QMargins margins = centralWidget()->layout()->contentsMargins();
    const double face = m_faceplate->artWidth();
    if (face > 0) m_shell->fitBar(face, centralWidget()->width() - margins.left() - margins.right());
}

bool MainWindow::eventFilter(QObject* watched, QEvent* event) {
    if (watched == centralWidget() && event->type() == QEvent::Resize) applyView();
    return QMainWindow::eventFilter(watched, event);
}

// ── Host keys ───────────────────────────────────────────────────────────

void MainWindow::keyPressEvent(QKeyEvent* event) {
    if (event->isAutoRepeat()) {   // a key held is held, not repeated
        event->accept();
        return;
    }
    // The host key as Qt reports it; the product's keyboard map in the
    // session decides what it types. A bare modifier is no key.
    const auto down = m_hostKeys.press(*event);
    if (!down) {
        QWidget::keyPressEvent(event);
        return;
    }
    m_controller->hostKeyDown(*down);
    if (calcu::qt6::commandModifier(event->modifiers())) {   // a shortcut no action claimed
        QWidget::keyPressEvent(event);
        return;
    }
    event->accept();
}

void MainWindow::keyReleaseEvent(QKeyEvent* event) {
    if (event->isAutoRepeat()) {
        event->accept();
        return;
    }
    const auto up = m_hostKeys.release(*event);
    if (!up) {
        QWidget::keyReleaseEvent(event);
        return;
    }
    m_controller->hostKeyUp(*up);
    event->accept();
}

void MainWindow::inputMethodEvent(QInputMethodEvent* event) {
    // The preedit isn't shown; the committed text goes to the session, which
    // types each character by the keyboard map (one with no key is dropped).
    if (!event->commitString().isEmpty()) m_controller->hostText(event->commitString().toStdString());
    event->accept();
}

QVariant MainWindow::inputMethodQuery(Qt::InputMethodQuery query) const {
    switch (query) {
    case Qt::ImEnabled:
        return true;
    case Qt::ImHints:
        return static_cast<int>(Qt::ImhNoPredictiveText | Qt::ImhNoAutoUppercase);
    case Qt::ImCursorRectangle:
        // No text cursor: input-method popups go to the LCD, where the typing shows.
        if (m_lcd) return QRect(m_lcd->mapTo(this, QPoint(0, 0)), m_lcd->size());
        return QRect();
    default:
        return QMainWindow::inputMethodQuery(query);
    }
}

void MainWindow::changeEvent(QEvent* event) {
    if (event->type() == QEvent::ActivationChange && !isActiveWindow()) releaseHeldKeys();
    QMainWindow::changeEvent(event);
}

void MainWindow::releaseHeldKeys() {
    if (m_controller) m_controller->focusLost();   // every held key comes up
    m_hostKeys.clear();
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
