#include "Faceplates1403.hpp"

#include "Faceplate1403Layout.hpp"
#include "LcdLayout1403.hpp"
#include "Machine/Models1403.hpp"

namespace c1403 {

namespace shell = calcu::shell;

namespace {

// Each model's art, and the table and the LCD of its layout group.
struct Faceplate {
    const char* model;
    const char* art;
    const shell::FaceplateLayout& (*layout)();
    const shell::DotMatrixLayout& (*lcd)();
};

constexpr Faceplate kFaceplates[] = {
    {kPc1403H, "pc1403h.webp", faceplate::pc1403Layout,
     lcd::layoutOf<faceplate::pc1403Layout, faceplate::pc1403Lcd, lcd::kPc1403Colours>},
    {kPc1403, "pc1403.webp", faceplate::pc1403Layout,
     lcd::layoutOf<faceplate::pc1403Layout, faceplate::pc1403Lcd, lcd::kPc1403Colours>},
    {kPc1401, "pc1401.webp", faceplate::pc1401Layout,
     lcd::layoutOf<faceplate::pc1401Layout, faceplate::pc1401Lcd, lcd::kPc1401Colours>},
    {kPc1402, "pc1402.webp", faceplate::pc1401Layout,
     lcd::layoutOf<faceplate::pc1401Layout, faceplate::pc1401Lcd, lcd::kPc1401Colours>},
    {kPc1421, "pc1421.webp", faceplate::pc1421Layout,
     lcd::layoutOf<faceplate::pc1421Layout, faceplate::pc1421Lcd, lcd::kPc1421Colours>},
    {kPc1460, "pc1460.webp", faceplate::pc1460Layout,
     lcd::layoutOf<faceplate::pc1460Layout, faceplate::pc1460Lcd, lcd::kPc1460Colours>},
    {kPc1360, "pc1360.webp", faceplate::pc1360Layout,
     lcd::layoutOf<faceplate::pc1360Layout, faceplate::pc1360Lcd, lcd::kPc1360Colours>},
    {kPc1350, "pc1350.webp", faceplate::pc1350Layout,
     lcd::layoutOf<faceplate::pc1350Layout, faceplate::pc1350Lcd, lcd::kPc1350Colours>},
    {kPc1350J, "pc1350jp.webp", faceplate::pc1350jLayout,
     lcd::layoutOf<faceplate::pc1350jLayout, faceplate::pc1350jLcd, lcd::kPc1350Colours>},
    {kPc1261, "pc1261.webp", faceplate::pc1261Layout,
     lcd::layoutOf<faceplate::pc1261Layout, faceplate::pc1261Lcd, lcd::kPc1261Colours>},
};

const Faceplate* faceplateOf(const calcu::machine::ModelId& model) {
    for (const Faceplate& f : kFaceplates)
        if (model.value == f.model) return &f;
    return nullptr;
}

} // namespace

const shell::FaceplateLayout* faceplateLayout(const calcu::machine::ModelId& model) {
    const Faceplate* f = faceplateOf(model);
    return f ? &f->layout() : nullptr;
}

const char* faceplateArt(const calcu::machine::ModelId& model) {
    const Faceplate* f = faceplateOf(model);
    return f ? f->art : nullptr;
}

const shell::DotMatrixLayout* lcd::layoutFor(const calcu::machine::ModelId& model) {
    const Faceplate* f = faceplateOf(model);
    return f ? &f->lcd() : nullptr;
}

} // namespace c1403
