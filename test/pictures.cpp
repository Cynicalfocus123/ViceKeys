// Draws the window's screens as SVG files into the folder given. GPL-3.0.
#include "hand.hpp"
int main(int, char** v) {
    const std::string d = v[1]; Hand h; h.ui.start(d + "/p"); h.ui.status = "ViceKeys plays the keys."; h.ui.show("foot"); h.ui.sel = "G"; h.picture(d + "/01-foot.svg");
    h.drag("Jump", "L", 0, 0, false); h.picture(d + "/02-drag.svg"); h.up();
    h.press("Reload"); h.press("Press new key"); h.key("Q"); h.picture(d + "/03-swap.svg"); h.key("Esc");
    h.ui.show("heli"); h.ui.sel = "Mouse1"; h.picture(d + "/04-heli.svg"); h.ui.show("car"); h.ui.sel = "W"; h.picture(d + "/05-car.svg");
    h.ui.show("foot"); h.ui.sel = "Z"; h.frame(); h.press("Set action"); h.picture(d + "/06-set.svg"); h.key("Esc");
    h.click(780, 563); h.type("horn"); h.picture(d + "/07-search.svg"); h.key("Esc");
    h.press("Settings"); h.picture(d + "/08-settings.svg"); h.press("Back to keys"); h.ui.show("plane"); h.picture(d + "/09-plane.svg");
    for (auto& s : core::STATES) { core::Doc x = Store::original(); core::Model m(x); std::vector<core::View> w; for (auto& t : core::STATES) w.push_back(core::stateView(m, t)); for (auto& i : core::issues(m, w)) if (i.state == s.id) printf("%-10s %s\n", s.id, i.text.c_str()); }
    core::Model m(Store::original()); for (auto& i : m.issues) printf("FILE %s\n", i.c_str());
}
