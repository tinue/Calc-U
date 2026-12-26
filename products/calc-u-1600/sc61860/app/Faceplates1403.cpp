#include "Faceplates1403.hpp"

#include <vector>

#include "Faceplate1403Layout.hpp"
#include "LcdLayout1403.hpp"

namespace c1403 {

namespace shell = calcu::shell;

namespace {

const faceplate::ModelPlate* rowOf(const calcu::machine::ModelId& model) {
    for (const faceplate::ModelPlate& m : faceplate::modelPlates())
        if (model.value == m.model) return &m;
    return nullptr;
}

const faceplate::Plate* plateOf(const calcu::machine::ModelId& model) {
    const faceplate::ModelPlate* m = rowOf(model);
    return m ? &faceplate::plates()[m->plate] : nullptr;
}

} // namespace

const shell::FaceplateLayout* faceplateLayout(const calcu::machine::ModelId& model) {
    const faceplate::Plate* p = plateOf(model);
    return p ? &p->layout : nullptr;
}

const char* faceplateArt(const calcu::machine::ModelId& model) {
    const faceplate::ModelPlate* m = rowOf(model);
    return m ? m->art : nullptr;
}

const faceplate::Lcd* faceplateGlass(const calcu::machine::ModelId& model) {
    const faceplate::Plate* p = plateOf(model);
    return p ? &p->lcd : nullptr;
}

const shell::DotMatrixLayout* lcd::layoutFor(const calcu::machine::ModelId& model) {
    // Made once, one per plate: the GUIs keep pointers to them.
    static const std::vector<shell::DotMatrixLayout> layouts = [] {
        std::vector<shell::DotMatrixLayout> out;
        for (const faceplate::Plate& p : faceplate::plates()) out.push_back(make(p));
        return out;
    }();
    const faceplate::ModelPlate* m = rowOf(model);
    return m ? &layouts[m->plate] : nullptr;
}

} // namespace c1403
