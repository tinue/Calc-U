// The library's bundled templates (library/media/floppies, cassettes): each
// has its place in its picker, `menu-sort`, distinct within its folder.
#include "TestHarness.hpp"
#include "formats/Yaml.hpp"
#include "media/SourceTreeMedia.hpp"
#include "testing/Files.hpp"

#include <filesystem>
#include <set>
#include <string>

using namespace calcu::media;

TEST(bundled_templates_have_menu_sort) {
    namespace fs = std::filesystem;
    for (const std::string& folder : {sourceTreeFloppies(), sourceTreeCassettes()}) {
        std::set<std::string> seen;
        int files = 0;
        for (const auto& f : fs::directory_iterator(folder)) {
            if (f.path().extension() != ".yaml") continue;
            ++files;
            calcu::formats::YamlNode root;
            std::string problem;
            CHECK(calcu::formats::parseYaml(calcu::testing::readText(f.path()), &root, &problem));
            const calcu::formats::YamlNode* sort = root.find("menu-sort");
            std::string v;
            CHECK(sort && sort->asString(&v, &problem) && !v.empty());
            CHECK(seen.insert(v).second);   // two templates never share a place
        }
        CHECK(files > 0);
    }
}
