#include "app/KeyLayout/Faceplates.hpp"

#include "app/KeyLayout/PC1500KeyLayout.hpp"
#include "app/KeyLayout/PC1600KeyLayout.hpp"

namespace KeyLayout {

const calcu::shell::FaceplateLayout& layoutFor(const calcu::machine::ModelId& model) {
    // PC-1500 and PC-1500A share the art apart from the model-name text.
    return model.value == "PC-1600" ? pc1600Layout() : pc1500Layout();
}

} // namespace KeyLayout
