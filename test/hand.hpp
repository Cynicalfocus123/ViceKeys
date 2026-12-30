// A player for the tests: moves the mouse, presses keys, and draws the window as an SVG. GPL-3.0.
#pragma once
#include <windows.h>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>
#include "../src/keys.hpp"
#include "../src/ui.hpp"
struct Hand {
    static constexpr float SW = 1920, SH = 1200; UI ui; Canvas c; Input in; std::ostringstream svg; int clips = 0; std::string pasted;
    static float measure(const char* s, float px, int f) {
        static HDC dc = CreateCompatibleDC(nullptr); static HFONT fonts[3] = {};
        if (!fonts[0]) { fonts[0] = CreateFontW(-1000, 0, 0, 0, 400, 0, 0, 0, 1, 0, 0, 4, 0, L"Segoe UI"); fonts[1] = CreateFontW(-1000, 0, 0, 0, 600, 0, 0, 0, 1, 0, 0, 4, 0, L"Segoe UI Semibold"); fonts[2] = CreateFontW(-1000, 0, 0, 0, 700, 0, 0, 0, 1, 0, 0, 4, 0, L"Bahnschrift"); }
        SelectObject(dc, fonts[f]); wchar_t w[1024]; int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, w, 1024) - 1; SIZE z{}; GetTextExtentPoint32W(dc, w, n, &z); return z.cx * px / 1000;
    }
    Hand() {
        c.box = [this](float x, float y, float w, float h, uint32_t k, float r) { char b[300]; snprintf(b, sizeof b, "<rect x='%.2f' y='%.2f' width='%.2f' height='%.2f' rx='%.2f' fill='#%06X' fill-opacity='%.2f'/>\n", x * SW, y * SH, w * SW, h * SH, std::min(r * SH, h * SH / 2), k >> 8, (k & 255) / 255.0); svg << b; };
        c.text = [this](const char* s, float x, float y, float size, uint32_t k, int al, int f) { static const float up[] = {1.079f, 1.079f, 1.0f}; std::string e; for (; *s; s++) e += *s == '<' ? "&lt;" : *s == '&' ? "&amp;" : std::string(1, *s); char b[300];
            snprintf(b, sizeof b, "<text x='%.2f' y='%.2f' font-size='%.2f' font-family='%s' font-weight='%d' text-anchor='%s' fill='#%06X'>", x * SW, (y + up[f] * size) * SH, size * SH, f == 2 ? "Bahnschrift" : "Segoe UI", f == 0 ? 400 : f == 1 ? 600 : 700, al == 1 ? "middle" : al ? "end" : "start", k >> 8); svg << b << e << "</text>\n"; };
        c.width = [](const char* s, float size, int f) { return measure(s, size * SH, f) / SW; };
        c.clip = [this](float x, float y, float w, float h) { char b[300]; clips++; snprintf(b, sizeof b, "<clipPath id='c%d'><rect x='%.1f' y='%.1f' width='%.1f' height='%.1f'/></clipPath><g clip-path='url(#c%d)'>\n", clips, x * SW, y * SH, w * SW, h * SH, clips); svg << b; };
        c.unclip = [this] { svg << "</g>\n"; }; c.clipboard = [this] { return pasted; };
    }
    void frame() { svg.str(""); clips = 0; ui.frame(c, in, SW, SH); in.click = false; in.wheel = 0; in.keys.clear(); }
    void at(float x, float y) { const float u = std::min(SW * 0.97f / 1440, SH * 0.97f / 870); in.x = ((SW - 1440 * u) / 2 + x * u) / SW; in.y = ((SH - 870 * u) / 2 + y * u) / SH; }
    void down() { in.click = in.held = true; frame(); } void up() { in.held = false; frame(); frame(); }
    void click(float x, float y) { at(x, y); frame(); down(); up(); }
    void key(const char* k, const char* text = "", bool ctrl = false) { in.keys.push_back({k, text, ctrl}); frame(); frame(); }
    void type(const char* t) { for (; *t; t++) { std::string s(1, *t); key(core::upper(s).c_str(), s.c_str()); } }
    // the middle of what the window writes: finds a text of the last picture
    bool find(const std::string& t, float& x, float& y, int nth = 0) {   // nth -1: the last one
        const std::string s = svg.str(); size_t i = 0; if (nth < 0) { i = s.rfind(">" + t + "</text>"); if (i == std::string::npos) return false; nth = 0; } for (;;) { i = s.find(">" + t + "</text>", i); if (i == std::string::npos) return false; if (!nth--) break; i++; }
        size_t a = s.rfind("<text", i); float px, py, size; sscanf(s.c_str() + a, "<text x='%f' y='%f' font-size='%f'", &px, &py, &size); const std::string tag = s.substr(a, i - a); const float w = measure(t.c_str(), size, 1);
        x = (px + (tag.find("'middle'") != std::string::npos ? 0 : tag.find("'end'") != std::string::npos ? -w / 2 : w / 2)) / SW; y = (py - size * 0.35f) / SH; return true;
    }
    bool press(const std::string& t, int nth = 0) { frame(); float x, y; if (!find(t, x, y, nth)) { printf("  no \"%s\" on the screen\n", t.c_str()); return false; } in.x = x; in.y = y; frame(); down(); up(); return true; }
    bool drag(const std::string& a, const std::string& b, int na = 0, int nb = 0, bool let = true) {
        frame(); float x, y, x2, y2; if (!find(a, x, y, na)) { printf("  no \"%s\" to drag\n", a.c_str()); return false; } in.x = x; in.y = y; frame(); down(); in.x += 0.02f; frame();
        if (!find(b, x2, y2, nb)) { printf("  no \"%s\" to drop on\n", b.c_str()); up(); return false; } in.x = x2; in.y = y2; frame(); if (let) up(); return true;
    }
    void picture(const std::string& file) { frame(); std::ofstream f(file, std::ios::binary); f << "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 1920 1200'><rect width='1920' height='1200' fill='#41584f'/>\n" << svg.str() << "</svg>"; }
};
