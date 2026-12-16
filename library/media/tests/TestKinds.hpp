#pragma once
#include "TestMachines.hpp"
#include "media/Kind.hpp"
#include <optional>
#include <string>
#include <vector>

// The kinds of medium built for the tests: a YAML-like
// codec of their own, one `key: value` per line, version 2 (any other is
// not read):
//
//   format: test-disk        (test-card, test-disk, test-module)
//   format-version: 2
//   name: Work               the name tag; optional
//   description: …
//   template: true           optional
//   write-protect: false     test-module: the switch (always has one)
//   companion: Work.dat      optional: the content after "+" lives there
//   saved: …                 written by the codec
//   content: abc             the content's bytes (TestMediumContent)
//
//   test-card    `.testcard.yaml`, the pass-through `reader` of test-seg,
//                sides 0 and 1, the implicit template `Fresh` (content ""),
//                in-file media; steps test-card: (needs time), test-arm:;
//                saveas: { test-card: … }; the header key test-cards: of the
//                media tests defines in-file cards (Calc-U-59's
//                magnetic-cards: in the library's form).
//   test-disk    `.testdisk.yaml`, the holding `drive` of test-dot and
//                `hub-disk` of test-hub; step test-disk:, eject: disk,
//                saveas: { place: disk }; a companion file when the content
//                holds "+".
//   test-module  `.testmodule.yaml`, held by a module slot: the medium of
//                test-memory-module, with the write-protect switch.

namespace calcu::media::test {

namespace mt = calcu::machine::test;

// The bundled folders of the kinds (empty: none).
struct TestKindFolders {
    std::string disks, modules, cards;
};
std::vector<KindDecl> testKinds(const TestKindFolders& = {});

// A file of a test kind, as the codec reads it.
struct TestFile {
    std::string format = "test-disk";
    int version = 2;
    std::string name, description, insertNotice, content;
    bool isTemplate = false;
    std::optional<int> menuSort;
    std::optional<bool> writeProtect;
    std::string companion;
    std::string text() const;
};
std::string contentOf(const Content&);   // the bytes of a TestMediumContent, "" otherwise
Content contentFrom(std::string bytes);

} // namespace calcu::media::test
