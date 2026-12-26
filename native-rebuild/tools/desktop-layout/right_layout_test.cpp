#include "right_layout.h"
#include <cstdlib>

using namespace desktop_layout_probe;
void Check(bool valid) { if (!valid) std::abort(); }
int main() {
    const std::vector<Point> current{{15,22},{15,122},{15,222},{115,22},{115,122}};
    const auto plan = RightLayout({0,0,900,500},{100,100},current,true);
    Check(plan && plan->size() == current.size());
    Check(Same((*plan)[0],{715,122}) && Same((*plan)[1],{715,222}) &&
          Same((*plan)[2],{715,322}) && Same((*plan)[3],{615,122}));
    // Work-area offsets, including a virtual screen with negative origin.
    const auto moved = RightLayout({-900,35,0,535},{100,100},current,true);
    Check(moved && Same((*moved)[0],{-185,222}));
    Check(!RightLayout({0,0,300,300},{100,100},current,true));
    Check(!RightLayout({0,0,900,500},{100,100},{{15,22},{14,222}},true));
    Check(RightLayout({0,0,900,500},{100,100},{{15,22},{14,222}},false).has_value());
    Check(!RightLayout({0,0,900,500},{0,100},current,true));
}
