#pragma once
#include "debugger/Inspector.hpp"
#include "qt6/PanelFrame.hpp"
#include <QString>
#include <string>
#include <vector>

class QMenu;
class QPlainTextEdit;
class QPushButton;

// The INSPECTOR of the Qt6 component set (the Web's ShellInspector): the
// machine's state as text, in the library's panel frame. The views are the
// product's (debugger/Inspector.hpp); the panel reaches them through the
// session's requests `inspector-menu` and `inspector-view`, as the Web page
// and the harness's `inspect` do, so it names no product.
//
// The button bar, left to right: a pill per view of the group `pill`
// (Pointers), the pill menus Memory ▾ and Dump ▾ (each only when the
// machine has views of its group, filled anew each time it opens: what
// applies depends on what is plugged in), the stretch, the product's own
// pills (addPill, Calc-U-1600's Module YAML), Clear last. The pills follow
// the machine: the menu is asked again when the control state's model
// changes. What the session puts into the INSPECTOR of its own accord (the
// topic `inspector-text`: a machine-code load's advice) is added as a view
// is; an entry with `clear` (a preset built a new machine) empties the
// output first. The lines of the session's `log` are added too. The output is a ring of the last entries, a page of the
// newest shown after a long view. Its text shrinks to fit the panel's
// width (shell::fitTextSize), between the fixed font's size and 7 px;
// below that it scrolls sideways.
//
// Object names, under the panel's `name`: `<name>` the panel,
// `<name>-output` the output, `<name>.<view>` a view's pill,
// `<name>.memory`, `<name>.dump`, `<name>.clear`.

namespace calcu::qt6 {

class SessionHost;

class InspectorPanel : public PanelFrame {
    Q_OBJECT
public:
    InspectorPanel(const shell::Chrome&, SessionHost&, const QString& name, QWidget* parent = nullptr);
    ~InspectorPanel() override;

    // A product's pill, before Clear: `objectName` as given.
    QPushButton* addPill(const QString& text, const QString& objectName, const QString& toolTip = {});
    // Entries at the end of the output, each one ring entry (a view is one).
    void append(const std::vector<std::string>& entries);
    // Asks the menu again and puts the view pills and the pill menus up.
    void refreshPills();

    // Text selected (with the mouse) in the output, "" if none;
    // `outputSelectionChanged` fires when that changes -- Edit ▸ Copy then
    // copies it instead of the screen.
    QString selectedOutputText() const;

signals:
    void outputSelectionChanged(bool hasSelection);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void fitToWidth();
    QPushButton* insertPill(int at, const QString& text, const QString& objectName, const QString& toolTip = {});
    std::vector<debugger::InspectorEntry> menu() const;
    void fillMenu(QMenu*, debugger::InspectorGroup);
    void showView(const std::string& name);
    void appendLines(const std::vector<std::string>& lines);   // as one entry (none: nothing)
    void refreshOutput();
    void clear();

    SessionHost& host_;
    QString name_;
    std::string model_;   // the control state's model the pills were last asked for
    QPlainTextEdit* output_ = nullptr;
    QString widestLine_;   // the shown text's widest line at the fixed font's size
    std::vector<QPushButton*> viewPills_;
    std::vector<std::string> viewPillNames_;
    QPushButton* memory_ = nullptr;   // Memory ▾
    QPushButton* dump_ = nullptr;     // Dump ▾
    QPushButton* clear_ = nullptr;

    // The ring of entries and its paging: after a burst longer than a page
    // only the newest page, else up to kPageCap pages; the ring holds no
    // more than can be shown.
    static constexpr int kLinesPerPage = 40;
    static constexpr int kPageCap = 10;
    static constexpr int kRingCap = kLinesPerPage * kPageCap;
    std::vector<std::string> ring_ = std::vector<std::string>(kRingCap);
    int head_ = 0;
    int lastShownHead_ = 0;
};

} // namespace calcu::qt6
