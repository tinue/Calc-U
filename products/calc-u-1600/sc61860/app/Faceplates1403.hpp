#pragma once
#include "machine/Ids.hpp"
#include "shell/FaceplateLayout.hpp"

// The faceplates of the SC61860 models, one source for every GUI: the
// generator's layouts (app/Faceplate1403Layout) and the art by model.

namespace c1403 {

// The faceplate of the model, or null: it has none (the PC-1421, PC-1261,
// PC-1460 and PC-1350).
const calcu::shell::FaceplateLayout* faceplateLayout(const calcu::machine::ModelId&);

// The file name of the model's faceplate art (faceplate/build.sh; Qt's
// :/faceplates/, the Web's img/), or null: the model has none.
const char* faceplateArt(const calcu::machine::ModelId&);

} // namespace c1403
