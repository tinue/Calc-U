// The library's bundled templates (library/media/floppies, cassettes): each
// has its place in its picker, `menu-sort`, distinct within its folder.
#include "TestHarness.hpp"
#include "formats/Yaml.hpp"
#include "media/SourceTreeMedia.hpp"

#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>

using namespace calcu::media;

TEST(bundled_templates_have_menu_sort) {
    namespace fs = std::filesystem;
    for (const std::string& folder : {sourceTreeFloppies(), sourceTreeCassettes()}) {
        std::set<long> seen;
        int files = 0;
        for (const auto& f : fs::directory_iterator(folder)) {
            if (f.path().extension() != ".yaml") continue;
            ++files;
            std::ifstream in(f.path());
            std::stringstream text;
            text << in.rdbuf();
            calcu::formats::YamlNode root;
            std::string problem;
            CHECK(calcu::formats::parseYaml(text.str(), &root, &problem));
            const calcu::formats::YamlNode* sort = root.find("menu-sort");
            long v = 0;
            CHECK(sort && sort->asInt(&v, &problem));
            CHECK(seen.insert(v).second);   // two templates never share a place
        }
        CHECK(files > 0);
    }
}
