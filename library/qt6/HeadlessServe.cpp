#include "qt6/HeadlessServe.hpp"

#include <QCoreApplication>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include "harness/cli/Cli.hpp"
#include "qt6/BundledData.hpp"

namespace calcu::qt6 {

std::optional<int> serveIfAsked(int argc, char** argv, harness::ProductFactory make, const QString& appFolder) {
    int at = 0;
    for (int i = 1; i < argc && !at; ++i)
        if (std::strcmp(argv[i], "--serve") == 0) at = i;
    if (!at) return std::nullopt;
    const QCoreApplication core(argc, argv);   // applicationDirPath(); no window, no event loop
    const std::string data = bundledDataDir(appFolder).toStdString();
    std::vector<std::unique_ptr<harness::HarnessProduct>> products;
    products.push_back(make());
    std::vector<std::string> args{"--product", std::string(products.front()->shortName()), "--json", "serve"};
    // calcu's options after `serve`: it takes them there (`serve --dap <port>`).
    for (int i = at + 1; i < argc; ++i) args.emplace_back(argv[i]);
    return harness::cli::run(args, harness::cli::standardIo(), std::move(products), data);
}

} // namespace calcu::qt6
