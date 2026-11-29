#pragma once
#include "machine/Ids.hpp"
#include "shell/FaceplateLayout.hpp"

// The faceplate of each model: its art's size, its LCD's and its keys'
// rectangles in the art's pixels (the library's FaceplateLayout, which
// fits it into a pane and finds the key under a point).
namespace KeyLayout {

// The PC-1600 has its own art, the PC-1500 and PC-1500A share one.
const calcu::shell::FaceplateLayout& layoutFor(const calcu::machine::ModelId& model);

} // namespace KeyLayout
