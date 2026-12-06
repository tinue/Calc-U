#pragma once
#include "harness/Product.hpp"
#include <QString>
#include <optional>

// `<App> --serve [<calcu options>]`: the app without a window runs the
// harness's `serve` (docs/formats/harness.md) on the files it carries, the
// same as `calcu --product <p> --json serve` on the source tree: JSON
// command lines on standard input, one reply each on standard output, the
// app log on standard error. The options after `--serve` are calcu's
// (`--save-folder`, `--clock`, `--dap <port>`, …); no settings file of the
// app is read or written unless `--settings` names one.

namespace calcu::qt6 {

// With `--serve` among the arguments: the run's exit status, after it;
// else std::nullopt and nothing is done. Called first in main(), before
// any QApplication: it makes only a QCoreApplication, for the program's
// folder. `appFolder`: the app's folder under share/ ("calc-u-1600"), as
// for bundledDataDir().
std::optional<int> serveIfAsked(int argc, char** argv, harness::ProductFactory, const QString& appFolder);

} // namespace calcu::qt6
