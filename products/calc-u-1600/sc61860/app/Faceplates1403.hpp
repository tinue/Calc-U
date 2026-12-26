#pragma once
#include "Faceplate1403Layout.hpp"
#include "machine/Ids.hpp"
#include "shell/FaceplateLayout.hpp"

// The faceplates of the SC61860 models, one source for every GUI: the
// generator's layouts (app/Faceplate1403Layout) and the art by model.

namespace c1403 {

// The faceplate of the model, or null for a model of
// another family.
const calcu::shell::FaceplateLayout* faceplateLayout(const calcu::machine::ModelId&);

// The file name of the model's faceplate art (faceplate/build.sh; Qt's
// :/faceplates/, the Web's img/), or null likewise.
const char* faceplateArt(const calcu::machine::ModelId&);

// The LCD of the model's faceplate as the generator draws it, or null likewise.
const faceplate::Lcd* faceplateGlass(const calcu::machine::ModelId&);

} // namespace c1403
