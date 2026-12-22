#include "qt6/SettingControls.hpp"
#include "qt6/Shell.hpp"
#include "shell/HostAppLog.hpp"
#include "shell/Inputs.hpp"
#include "shell/ObjectNames.hpp"
#include <QComboBox>
#include <QSignalBlocker>
#include <QSlider>
#include <QSpinBox>
#include <QUrl>
#include <limits>
#include <utility>

namespace calcu::qt6 {

namespace {

QString q(const std::string& s) { return QString::fromStdString(s); }
QString nameOf(const shell::DialogRow& row) { return q(shell::names::setting(row.section, row.key)); }

} // namespace

void sendSetting(Shell& shell, const shell::DialogRow& row, sessions::Value value) {
    shell.sendChecked(shell::commands::kSetSetting,
                      sessions::Value::object({{"section", row.section}, {"key", row.key}, {"value", std::move(value)}}));
}

QComboBox* settingPicker(Shell& shell, const shell::ShownRow& r, QWidget* parent, QWidget* window, std::function<void()> asSet) {
    auto* box = new QComboBox(parent);
    box->setObjectName(nameOf(r.row));
    for (const auto& [v, l] : r.choices) box->addItem(q(l), q(v));
    const bool chooses = !r.chooseLabel.empty();
    if (chooses) box->addItem(q(r.chooseLabel), QString());
    QObject::connect(box, &QComboBox::activated, box, [&shell, row = r.row, box, window, chooses, asSet = std::move(asSet)](int index) {
        if (!chooses || index != box->count() - 1) {
            sendSetting(shell, row, box->itemData(index).toString().toStdString());
            return;
        }
        const QString file = shell.choosers().file(window, QStringLiteral("Startup preset for %1").arg(q(row.key)),
                                                   shell.startFolder("presets"), q(shell.product().presetFilter));
        // Checked first: a preset that does not pass is a notice, the setting unchanged.
        if (!file.isEmpty())
            shell.sendChecked(shell::commands::kChooseStartupPreset,
                              sessions::Value::object({{"model", row.key}, {"ref", file.toStdString()}}));
        asSet();
    });
    return box;
}

void showPicker(QComboBox& box, const shell::ShownRow& r) {
    QSignalBlocker block(&box);
    box.setCurrentIndex(box.findData(q(r.value)));
}

QSpinBox* settingNumber(Shell& shell, const shell::ShownRow& r, QWidget* parent) {
    auto* spin = new QSpinBox(parent);
    spin->setObjectName(nameOf(r.row));
    spin->setRange(r.min ? static_cast<int>(*r.min) : 0, r.max ? static_cast<int>(*r.max) : std::numeric_limits<int>::max());
    spin->setKeyboardTracking(false);   // Enter, or the field left
    QObject::connect(spin, &QSpinBox::valueChanged, spin,
                     [&shell, row = r.row](int v) { sendSetting(shell, row, std::to_string(v)); });
    return spin;
}

void showNumber(QSpinBox& spin, const shell::ShownRow& r) {
    const int v = q(r.value).toInt();
    if (spin.value() == v) return;   // setValue would undo what is being typed
    QSignalBlocker block(&spin);
    spin.setValue(v);
}

QSlider* settingSlider(Shell& shell, const shell::ShownRow& r, QWidget* parent) {
    auto* slider = new QSlider(Qt::Horizontal, parent);
    slider->setObjectName(nameOf(r.row));
    slider->setRange(static_cast<int>(*r.min), static_cast<int>(*r.max));   // a slider's row has both
    QObject::connect(slider, &QSlider::valueChanged, slider,
                     [&shell, row = r.row](int v) { sendSetting(shell, row, std::to_string(v)); });
    return slider;
}

void showSlider(QSlider& slider, const shell::ShownRow& r) {
    if (slider.isSliderDown()) return;
    QSignalBlocker block(&slider);
    slider.setValue(q(r.value).toInt());
}

void chooseSettingFolder(Shell& shell, const shell::DialogRow& row, const std::string& shown, QWidget* window) {
    QString start = q(shown);
    if (start.startsWith(QLatin1Char('~'))) start = q(shell::read::text(shell.inputs().settings, "home")) + start.mid(1);
    const QString folder = shell.choosers().folder(window, q(row.label), start);
    if (!folder.isEmpty()) sendSetting(shell, row, folder.toStdString());
}

void openSettingFolder(Shell& shell, const shell::DialogRow& row) {
    for (const auto& r : shell::read::elements(shell.inputs().settings, "rows"))
        if (shell::read::text(r, "section") == row.section && shell::read::text(r, "key") == row.key) {
            const std::string folder = shell::read::text(r, "inUse");
            if (!shell.choosers().openUrl(QUrl::fromLocalFile(q(folder))))
                shell::hostAppLog().warn("The folder " + folder + " could not be shown.");
        }
}

std::string structureOf(const std::vector<shell::ShownSection>& ss) {
    std::string s;
    for (const auto& sec : ss) {
        s += sec.title + "{";
        for (const auto& r : sec.rows) {
            s += r.row.section + "." + r.row.key + std::to_string(static_cast<int>(r.row.widget)) + "(";
            for (const auto& [v, l] : r.choices) s += v + "=" + l + ",";
            s += ")";
        }
        s += "}";
    }
    return s;
}

} // namespace calcu::qt6
