#include "Faceplates1403.hpp"

#include "Faceplate1403Layout.hpp"
#include "Machine/Models1403.hpp"

namespace c1403 {

namespace shell = calcu::shell;

namespace {

// Each model's art and the table of its layout group.
struct Faceplate {
    const char* model;
    const char* art;
    const shell::FaceplateLayout& (*layout)();
};

constexpr Faceplate kFaceplates[] = {
    {kPc1403H, "pc1403h.png", faceplate::pc1403Layout},
    {kPc1403, "pc1403.png", faceplate::pc1403Layout},
    {kPc1401, "pc1401.png", faceplate::pc1401Layout},
    {kPc1402, "pc1402.png", faceplate::pc1401Layout},
    {kPc1360, "pc1360.png", faceplate::pc1360Layout},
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

} // namespace c1403
