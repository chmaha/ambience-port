#include "AmbienceGui.hpp"
#include "ValueText.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace ambience
{

namespace
{
constexpr double kPi = 3.14159265358979323846;

double clampd (double x, double a, double b) { return std::min (b, std::max (a, x)); }

bool isPrime (int n)
{
    if (n < 2) return false;
    for (int i = 2; (long long) i * i <= n; ++i)
        if (n % i == 0) return false;
    return true;
}

double warp (double f, double fs) { return std::tan ((3.141592 * std::min (f, 0.49 * fs)) / fs); }

double shape (double a, double b)
{
    if (std::abs (a - b) < 1e-12) return 1;
    const double gm = std::exp (a), gb = std::exp (b), x = std::exp (-2 * std::sqrt (a * b));
    return std::sqrt ((gm * gm - x) / (x - gb * gb));
}

void dampSection (double t, double rr, double ap, double& b0, double& b1, double& a1)
{
    const double az = rr * ap, a0 = 1 + ap * t;
    b0 = (1 + az * t) / a0; b1 = (az * t - 1) / a0; a1 = (ap * t - 1) / a0;
}

double mag2 (double b0, double b1, double a1, double cw) { return (b0 * b0 + b1 * b1 + 2 * b0 * b1 * cw) / (1 + a1 * a1 + 2 * a1 * cw); }

const int kNumThemes = 7;
const int kAutoTheme = 0;
const char* const kThemeNames[kNumThemes] = { "Auto", "Ember", "Violet", "Ocean", "Midnight", "Rose", "Copper" };
}

AmbienceGui::AmbienceGui (const Bank& b, GuiHost& h) : bank (b), host (h)
{
    auto ctl = [this] (int k, double x, double y, double c, const char* l) { kx[k] = wx (x); ky[k] = y; kc[k] = c; kl[k] = l; };
    const double r1 = 316, r2 = 446;
    ctl (2, 335, r1, 0, "TIME"); ctl (7, 407, r1, 0, "SIZE"); ctl (20, 479, r1, 0, "DIFFUSION");
    ctl (8, 551, r1, 0, "QUALITY"); ctl (15, 623, r1, 0, "SEED");
    ctl (10, 708, r1, 0, "PRE-DELAY"); ctl (9, 780, r1, 0, "WIDTH"); ctl (0, 852, r1, 0, "DRY");
    ctl (1, 924, r1, 0, "WET"); ctl (16, 996, r1, 0, "HOLD");
    ctl (3, 327, r2, 0, "LOW FREQ"); ctl (4, 393, r2, 0.6241961, "LOW MULT");
    ctl (5, 459, r2, 0, "HIGH FREQ"); ctl (6, 525, r2, 0.6241961, "HIGH MULT");
    ctl (11, 605, r2, 0, "LOW FREQ"); ctl (12, 671, r2, 0.75, "LOW CUT");
    ctl (13, 737, r2, 0, "HIGH FREQ"); ctl (14, 803, r2, 0.75, "HIGH CUT");
    ctl (17, 878, r2, 0, "AMOUNT"); ctl (18, 942, r2, 0, "ATTACK"); ctl (19, 1006, r2, 0, "RELEASE");
    if (noAuto() && themeIndex == kAutoTheme) themeIndex = 1;
    pbx = std::max (376.0, std::ceil (24 + titleWidth (0, 26) + 14 + titleWidth (1, 13) + 18));
    visibleCats();
    filter();
}

std::unique_ptr<AmbienceGui> makeGui (const Bank& bank, GuiHost& host)
{
    return std::make_unique<AmbienceGui> (bank, host);
}

void AmbienceGui::menuGeom (int n, int menuRow, double& x0, double& top, int& cols, int& rows, double& cw) const
{
    const int rowsMax = std::max (1, (designHeight() - 56) / 20);
    cols = std::max (1, std::min (3, (n + rowsMax - 1) / rowsMax));
    rows = (n + cols - 1) / cols;
    cw = cols == 1 ? 210 : 165;
    x0 = std::min (pbx + 170, kWidth - 8 - cols * cw);
    top = clampd (48 + (menuRow - 1) * 22, 48, designHeight() - 8 - rows * 20);
}

void AmbienceGui::visibleCats()
{
    nvc = 0;
    vc[nvc++] = 0;
    for (int c = 1; c < bank.numCats && nvc < 64; ++c)
        if (! bank.catSet || bank.catSet[c] == set) vc[nvc++] = c;
}

// Themes

int AmbienceGui::effectiveTheme() const
{
    if (themeIndex > 0 && themeIndex < kNumThemes) return themeIndex;
    if (noAuto()) return 1;
    return 1;
}

void AmbienceGui::menuColours (uint32_t& bg, uint32_t& fg, uint32_t& hiBg, uint32_t& hiFg, uint32_t& head) const
{
    AmbienceGui& self = const_cast<AmbienceGui&> (*this);
    const Theme saved = th;
    self.applyTheme (effectiveTheme());
    const auto pack = [] (Rgb c) {
        const auto q = [] (double v) { return (uint32_t) std::lround (std::clamp (v, 0.0, 1.0) * 255.0); };
        return 0xff000000u | (q (c.r) << 16) | (q (c.g) << 8) | q (c.b);
    };
    bg = pack (th.pn); fg = pack (th.t1); hiBg = pack (th.ac); hiFg = pack (th.bg1); head = pack (th.ac);
    self.th = saved;
}

void AmbienceGui::applyTheme (int t)
{
    if (t == 1)
        th = { { 0.165, 0.078, 0.063 }, { 0.071, 0.067, 0.063 }, { 0.141, 0.137, 0.141 }, { 0.5, 0.45, 0.45 },
               { 0.118, 0.051, 0.043 }, { 0.984, 0.302, 0.267 }, { 1, 0.56, 0.52 }, { 0.902, 0.871, 0.871 },
               { 0.812, 0.757, 0.757 }, { 0.561, 0.522, 0.518 }, { 0.078, 0.031, 0.031 }, { 0.29, 0.231, 0.22 },
               { 0.36, 0.29, 0.28 }, { 0.17, 0.13, 0.125 }, { 0.95, 0.92, 0.92 }, { 0.984, 0.302, 0.267 },
               { 0.12, 0.03, 0.03 }, { 0.25, 0.16, 0.15 } };
    else if (t == 2)
        th = { { 0.169, 0.165, 0.18 }, { 0.063, 0.063, 0.078 }, { 0.094, 0.09, 0.11 }, { 0.45, 0.43, 0.5 },
               { 0.075, 0.067, 0.09 }, { 0.624, 0.478, 0.976 }, { 0.79, 0.71, 1 }, { 0.91, 0.906, 0.918 },
               { 0.78, 0.776, 0.784 }, { 0.522, 0.518, 0.537 }, { 0.063, 0.063, 0.078 }, { 0.2, 0.2, 0.2 },
               { 0.26, 0.26, 0.27 }, { 0.14, 0.14, 0.15 }, { 0.91, 0.906, 0.918 }, { 0.624, 0.478, 0.976 },
               { 0.07, 0.04, 0.14 }, { 0.22, 0.21, 0.27 } };
    else if (t == 3)
        th = { { 0.239, 0.239, 0.243 }, { 0.141, 0.141, 0.157 }, { 0.188, 0.188, 0.204 }, { 0.5, 0.52, 0.56 },
               { 0.141, 0.141, 0.157 }, { 0.376, 0.694, 0.925 }, { 0.62, 0.85, 1 }, { 0.902, 0.902, 0.871 },
               { 0.824, 0.824, 0.788 }, { 0.557, 0.557, 0.533 }, { 0.102, 0.102, 0.11 }, { 0.255, 0.255, 0.263 },
               { 0.32, 0.32, 0.34 }, { 0.18, 0.18, 0.19 }, { 0.902, 0.902, 0.871 }, { 0.376, 0.694, 0.925 },
               { 0.03, 0.08, 0.13 }, { 0.2, 0.27, 0.36 } };
    else if (t == 4)
        th = { { 0.165, 0.18, 0.227 }, { 0.075, 0.09, 0.145 }, { 0.145, 0.153, 0.2 }, { 0.42, 0.46, 0.58 },
               { 0.086, 0.122, 0.204 }, { 0.247, 0.588, 0.984 }, { 0.55, 0.75, 1 }, { 0.902, 0.918, 0.965 },
               { 0.827, 0.847, 0.922 }, { 0.533, 0.565, 0.659 }, { 0.055, 0.067, 0.102 }, { 0.227, 0.239, 0.263 },
               { 0.3, 0.32, 0.37 }, { 0.16, 0.17, 0.21 }, { 0.902, 0.918, 0.965 }, { 0.247, 0.588, 0.984 },
               { 0.02, 0.06, 0.16 }, { 0.17, 0.21, 0.32 } };
    else if (t == 5)
        th = { { 0.227, 0.165, 0.196 }, { 0.094, 0.094, 0.11 }, { 0.173, 0.173, 0.188 }, { 0.52, 0.46, 0.5 },
               { 0.125, 0.125, 0.141 }, { 0.961, 0.239, 0.431 }, { 1, 0.6, 0.72 }, { 0.894, 0.847, 0.863 },
               { 0.757, 0.675, 0.706 }, { 0.522, 0.471, 0.49 }, { 0.071, 0.071, 0.078 }, { 0.192, 0.196, 0.208 },
               { 0.27, 0.27, 0.29 }, { 0.15, 0.15, 0.16 }, { 0.894, 0.847, 0.863 }, { 0.961, 0.239, 0.431 },
               { 0.14, 0.02, 0.06 }, { 0.25, 0.17, 0.21 } };
    else if (t == 6)
        th = { { 0.165, 0.133, 0.118 }, { 0.059, 0.059, 0.059 }, { 0.094, 0.094, 0.094 }, { 0.5, 0.45, 0.42 },
               { 0.075, 0.075, 0.075 }, { 0.973, 0.612, 0.459 }, { 1, 0.78, 0.64 }, { 0.925, 0.91, 0.89 },
               { 0.847, 0.827, 0.804 }, { 0.549, 0.525, 0.502 }, { 0.039, 0.039, 0.039 }, { 0.165, 0.165, 0.165 },
               { 0.24, 0.23, 0.22 }, { 0.13, 0.13, 0.13 }, { 0.925, 0.91, 0.89 }, { 0.973, 0.612, 0.459 },
               { 0.14, 0.06, 0.03 }, { 0.24, 0.18, 0.15 } };
}

// Primitives

void AmbienceGui::rspan (double x0, double y0, double x1, double y1, double rad, double yc)
{
    double d = yc < y0 + rad ? y0 + rad - yc : yc > y1 - rad ? yc - (y1 - rad) : 0;
    rcov = std::max (0.0, std::min (1.0, rad - d + 0.5));
    d = std::min (rad, d);
    const double ins = rad - std::sqrt (std::max (0.0, rad * rad - d * d));
    rl = x0 + ins; rr = x1 - ins;
}

void AmbienceGui::span (double lx, double rx, int j, double a)
{
    Gfx& g = *gfx;
    const double lc = std::ceil (lx), rc = std::floor (rx);
    if (rc >= lc)
    {
        g.a = a; if (rc > lc) g.rect (lc, j, rc - lc, 1);
        if (lc - lx > 0) { g.a = a * (lc - lx); g.rect (lc - 1, j, 1, 1); }
        if (rx - rc > 0) { g.a = a * (rx - rc); g.rect (rc, j, 1, 1); }
    }
    else if (rx > lx) { g.a = a * (rx - lx); g.rect (std::floor (lx), j, 1, 1); }
}

void AmbienceGui::frr (double x0, double y0, double x1, double y1, double rad, Rgb c, double a0)
{
    x0 = std::floor (x0 + 0.5); y0 = std::floor (y0 + 0.5); x1 = std::floor (x1 + 0.5); y1 = std::floor (y1 + 0.5);
    rad = std::max (0.0, std::min (rad, std::min (y1 - y0, x1 - x0) * 0.5));
    gfx->set (c.r, c.g, c.b, a0);
    for (int j = (int) y0; j < (int) y1; ++j)
    {
        rspan (x0, y0, x1, y1, rad, j + 0.5);
        if (rcov > 0) span (rl, rr, j, a0 * rcov);
    }
    gfx->a = 1;
}

void AmbienceGui::bord (double x0, double y0, double x1, double y1, double rad, double t, Rgb c, double a0)
{
    x0 = std::floor (x0 + 0.5); y0 = std::floor (y0 + 0.5); x1 = std::floor (x1 + 0.5); y1 = std::floor (y1 + 0.5);
    rad = std::max (0.0, std::min (rad, std::min (y1 - y0, x1 - x0) * 0.5));
    gfx->set (c.r, c.g, c.b, a0);
    for (int j = (int) y0; j < (int) y1; ++j)
    {
        rspan (x0, y0, x1, y1, rad, j + 0.5);
        const double ol = rl, orr = rr, oc = rcov;
        double il = 0, ir = 0, ic = 0;
        if (j + 0.5 > y0 + t && j + 0.5 < y1 - t)
        {
            rspan (x0 + t, y0 + t, x1 - t, y1 - t, std::max (0.0, rad - t), j + 0.5);
            il = rl; ir = rr; ic = rcov;
        }
        if (oc > 0)
        {
            if (ic <= 0) span (ol, orr, j, a0 * oc);
            else
            {
                span (ol, il, j, a0 * oc);
                span (ir, orr, j, a0 * oc);
                if (oc - ic > 0.004) span (il, ir, j, a0 * (oc - ic));
            }
        }
    }
    gfx->a = 1;
}

void AmbienceGui::text (double x, double y, const std::string& s, int fnt, Rgb c, double a, int ctr)
{
    Gfx& g = *gfx;
    g.useFont (fnt);
    g.set (c.r, c.g, c.b, a);
    double tw, tht;
    g.measure (s, tw, tht);
    g.x = ctr == 1 ? gsx (x) - tw * 0.5 : ctr == 2 ? gsx (x) - tw : gsx (x);
    g.y = gsy (y) - tht * 0.5;
    g.drawString (s);
}

void AmbienceGui::ann (double cx, double cy, double ri, double ro, double aa, double ab, Rgb c, double al)
{
    Gfx& g = *gfx;
    int py = (int) std::floor (cy - ro - 1);
    const int rows = (int) std::ceil (2 * ro + 3);
    for (int n = 0; n < rows; ++n, ++py)
    {
        const double ddy = py + 0.5 - cy;
        const double hwo = std::sqrt (std::max (0.0, (ro + 0.5) * (ro + 0.5) - ddy * ddy));
        if (hwo <= 0) continue;
        const double hwi = ri > 0.5 ? std::sqrt (std::max (0.0, (ri - 0.5) * (ri - 0.5) - ddy * ddy)) : 0;
        const int x0 = (int) std::floor (cx - hwo), x2 = (int) std::floor (cx + hwi), x3 = (int) std::ceil (cx + hwo);
        int x1 = (int) std::ceil (cx - hwi);
        if (hwi <= 0) x1 = x3 + 1;
        int px = x0;
        while (px <= x3)
        {
            const double ddx = px + 0.5 - cx;
            const double d = std::sqrt (ddx * ddx + ddy * ddy);
            const double cv = std::min (1.0, std::min (ro - d + 0.5, d - ri + 0.5));
            if (cv > 0)
            {
                const double t = std::atan2 (ddx, -ddy);
                const double ca = std::min (1.0, std::min ((t - aa) * d + 0.5, (ab - t) * d + 0.5));
                if (ca > 0) { g.set (c.r, c.g, c.b, al * cv * ca); g.rect (px, py, 1, 1); }
            }
            px += 1;
            if (px > x1 && px < x2) px = x2;
        }
    }
    g.a = 1;
}

void AmbienceGui::bar (double x0, double y0, double x1, double y1, double w)
{
    Gfx& g = *gfx;
    const double ca = g.a;
    const double ddx = x1 - x0, ddy = y1 - y0, ll = std::max (0.000001, ddx * ddx + ddy * ddy), hw = w * 0.5;
    const int bx0 = (int) std::floor (std::min (x0, x1) - hw - 1), bx1 = (int) std::ceil (std::max (x0, x1) + hw + 1);
    const int by0 = (int) std::floor (std::min (y0, y1) - hw - 1), by1 = (int) std::ceil (std::max (y0, y1) + hw + 1);
    for (int py = by0; py <= by1; ++py)
        for (int px = bx0; px <= bx1; ++px)
        {
            const double qx = px + 0.5, qy = py + 0.5;
            const double t = std::max (0.0, std::min (1.0, ((qx - x0) * ddx + (qy - y0) * ddy) / ll));
            const double ex = qx - (x0 + t * ddx), ey = qy - (y0 + t * ddy);
            const double cv = std::min (1.0, hw - std::sqrt (ex * ex + ey * ey) + 0.5);
            if (cv > 0) { g.a = ca * cv; g.rect (px, py, 1, 1); }
        }
    g.a = ca;
}

void AmbienceGui::title (int sid, double x, double y, double cap, Rgb c)
{
    Gfx& g = *gfx;
    const TitleData& td = *bank.title;
    const double s = cap * sc / td.cap;
    const double x0 = gsx (x), yb = gsy (y);
    const double bx = std::floor (x0);
    const int w = (int) std::ceil (td.w[sid] * s) + 3;
    int py = (int) std::floor (yb - td.y1[sid] * s) - 1;
    const int py1 = (int) std::ceil (yb - td.y0[sid] * s) + 1;
    std::vector<double> cov ((size_t) w + 2, 0.0), xs, ds;
    const float* e0 = td.edges + 4 * td.off[sid];
    for (; py <= py1; ++py)
    {
        for (int k = 0; k < 8; ++k)
        {
            const double ye = (yb - (py + (k + 0.5) / 8)) / s;
            xs.clear(); ds.clear();
            for (int i = 0; i < td.num[sid]; ++i)
            {
                const float* e = e0 + 4 * i;
                const double ey0 = e[1], ey1 = e[3];
                if ((ey0 <= ye) != (ey1 <= ye))
                {
                    const double t = x0 + (e[0] + (ye - ey0) * (e[2] - e[0]) / (ey1 - ey0)) * s - bx;
                    const double d = ey1 > ey0 ? 1 : -1;
                    size_t j = xs.size();
                    xs.push_back (t); ds.push_back (d);
                    while (j > 0 && xs[j - 1] > t) { xs[j] = xs[j - 1]; ds[j] = ds[j - 1]; --j; }
                    xs[j] = t; ds[j] = d;
                }
            }
            double wd = 0, xa = 0;
            for (size_t j = 0; j < xs.size(); ++j)
            {
                const double wp = wd;
                wd += ds[j];
                if (wp == 0 && wd != 0) xa = xs[j];
                if (wp != 0 && wd == 0)
                {
                    const double a = std::max (0.0, xa), bb = std::min ((double) w, xs[j]);
                    if (bb > a)
                    {
                        const int ia = (int) std::floor (a), ib = (int) std::floor (bb);
                        if (ia == ib) cov[ia] += (bb - a) * 0.125;
                        else
                        {
                            cov[ia] += (ia + 1 - a) * 0.125;
                            for (int i = ia + 1; i < ib; ++i) cov[i] += 0.125;
                            cov[ib] += (bb - ib) * 0.125;
                        }
                    }
                }
            }
        }
        for (int i = 0; i <= w; ++i)
        {
            if (cov[i] > 0.004) { g.set (c.r, c.g, c.b, std::min (1.0, cov[i])); g.rect (bx + i, py, 1, 1); }
            cov[i] = 0;
        }
    }
}

void AmbienceGui::panel (double x, double y, double w, double h, const char* ttl)
{
    const double xx = std::floor (gsx (x)), yy = std::floor (gsy (y)), ww = std::ceil (w * sc), hh = std::ceil (h * sc);
    const double rad = std::max (2.0, std::floor (10 * sc));
    frr (xx + 2, yy + 3, xx + ww + 2, yy + hh + 3, rad, { 0, 0, 0 }, 0.3);
    frr (xx, yy, xx + ww, yy + hh, rad, th.pn, 0.95);
    bord (xx, yy, xx + ww, yy + hh, rad, std::max (1.0, std::floor (sc + 0.5)), th.pe, 0.4);
    if (ttl && *ttl) text (x + w * 0.5, y + 16, ttl, 3, th.t2, 1, 1);
}

void AmbienceGui::section (double x0, double x1, double y, const char* ttl)
{
    Gfx& g = *gfx;
    double tw, tht;
    g.useFont (3); g.measure (ttl, tw, tht);
    const double cx = (x0 + x1) * 0.5;
    text (cx, y, ttl, 3, th.t2, 1, 1);
    g.set (th.pe.r, th.pe.g, th.pe.b, 0.55);
    const double lw = std::max (1.0, std::floor (sc + 0.4));
    g.rect (std::floor (gsx (x0)), std::floor (gsy (y)), std::max (1.0, std::floor (gsx (cx) - tw * 0.5 - 10 * sc) - std::floor (gsx (x0))), lw);
    const double rx = std::ceil (gsx (cx) + tw * 0.5 + 10 * sc);
    g.rect (rx, std::floor (gsy (y)), std::max (1.0, std::floor (gsx (x1)) - rx), lw);
}

// Values and tips

std::string AmbienceGui::valueText (int k, double v) const { return paramText (k, v); }

std::string AmbienceGui::tipText (int id) const
{
    switch (id)
    {
        case 2: return "Time: reverb time (RT60) of the mid band";
        case 7: return "Room Size: length of the delay network";
        case 20: return "Diffusion: all-pass smearing inside every delay line";
        case 8: return "Quality/Cpu: number of delay lines (2 .. 128)";
        case 15: return "Seed/Variation: picks one of 1001 room layouts";
        case 10: return "Pre-delay: delay before the reverb";
        case 9: return "Width: stereo width of the reverb";
        case 0: return "Dry Gain: level of the unprocessed signal";
        case 1: return "Wet Gain: level of the reverb";
        case 16: return "Hold: freeze the tail and mute the reverb input";
        case 3: return "Low X-Over Freq: where the low decay multiplier takes over";
        case 4: return "Low Time Mult: reverb time of the low band relative to Time";
        case 5: return "High X-Over Freq: where the high decay multiplier takes over";
        case 6: return "High Time Mult: reverb time of the high band relative to Time";
        case 11: return "Lowshelf Freq: corner of the output low shelf";
        case 12: return "Lowshelf Cut: gain of the output low shelf";
        case 13: return "Highshelf Freq: corner of the output high shelf";
        case 14: return "Highshelf Cut: gain of the output high shelf";
        case 17: return "Gating Amount: how hard quiet input closes the reverb";
        case 18: return "Gating Attack Time: how fast the gate opens";
        case 19: return "Gating Release Time: how fast the gate closes";
        case 30: return "Click to load this factory program";
        case 31: return "Show the programs by this author";
        case 32: return "Colour theme";
        case 33: return lock ? "Dry/Wet locked: program changes keep the current Dry and Wet"
                             : "Lock Dry/Wet: keep the current Dry and Wet when changing programs";
        default: return "";
    }
}

// Decay display

double AmbienceGui::meanLineLength() const
{
    const double fs = host.sampleRate() > 0 ? host.sampleRate() : 48000;
    const int n = 2 * (1 + (int) (get (8) * 63.0 + 0.5));
    const float sizeMs = (float) (12.0 * std::pow (16.0, (double) get (7)));
    const double length = n * (double) sizeMs * fs * (double) 0.001f + 0.5;
    int total = std::max ((int) length, n);
    while (! isPrime (total)) ++total;
    return (double) total / n;
}

void AmbienceGui::decay (int npts, double fs, double* out) const
{
    const double len = meanLineLength();
    const double tsec = 0.1 * std::pow (200, get (2)), ml = 0.1 * std::pow (40, get (4)), mh = 0.1 * std::pow (40, get (6));
    const double tl = warp (25 * std::pow (40, get (3)), fs), tq = warp (500 * std::pow (44, get (5)), fs);
    const double a = ((-3 * std::log (10.0)) * (len + 1)) / (tsec * fs);
    const double bl = a / ml, bh = a / mh, rlo = std::exp (bl - a), rhi = std::exp (bh - a), h = std::exp (a);
    double lb0, lb1, la1, hb0, hb1, ha1;
    dampSection (tl, rlo, shape (a, bl), lb0, lb1, la1);
    dampSection (tq, 1 / rhi, 1 / shape (a, bh), hb0, hb1, ha1);
    hb0 *= rhi; hb1 *= rhi;
    for (int i = 0; i < npts; ++i)
    {
        const double f = 20 * std::pow (1000, (double) i / (npts - 1));
        const double cw = std::cos (2 * kPi * std::min (f, 0.499 * fs) / fs);
        const double m = h * h * mag2 (lb0, lb1, la1, cw) * mag2 (hb0, hb1, ha1, cw);
        out[i] = m < 1 ? (-6 * (len + 1)) / (fs * std::log10 (std::max (m, 1e-18))) : 1000;
    }
}

double AmbienceGui::shelfDb (double f, double fs) const
{
    const double cw = std::cos (2 * kPi * std::min (f, 0.499 * fs) / fs);
    double gg = std::pow (10, (-18 + 24 * get (12)) / 20), t = warp (25 * std::pow (240, get (11)), fs), r = std::sqrt (gg);
    double nz = t * r, np = t / r;
    double m = mag2 ((1 + nz) / (1 + np), (nz - 1) / (1 + np), (np - 1) / (1 + np), cw);
    gg = std::pow (10, (-18 + 24 * get (14)) / 20); t = warp (250 * std::pow (88, get (13)), fs); r = std::sqrt (gg);
    nz = t / r; np = t * r;
    m *= mag2 ((gg * (1 + nz)) / (1 + np), (gg * (nz - 1)) / (1 + np), (np - 1) / (1 + np), cw);
    return 10 * std::log10 (std::max (m, 1e-12));
}

// Widgets

void AmbienceGui::knob (int k, bool hov)
{
    Gfx& g = *gfx;
    const double cx = gsx (kx[k]), cy = gsy (ky[k]), r = krad * sc;
    const double a0 = -140 * kPi / 180, a1 = 140 * kPi / 180;
    const double t = clampd (get (k), 0, 1);
    g.set (0, 0, 0, 0.4); g.circle (cx, cy + 2 * sc, r + 2 * sc);
    g.set (th.kr.r, th.kr.g, th.kr.b, 1); g.circle (cx, cy, r - 4 * sc);
    const Rgb body = hov ? th.kh : th.kb;
    g.set (body.r, body.g, body.b, 1); g.circle (cx, cy, r - 6 * sc);
    g.set (th.kc.r, th.kc.g, th.kc.b, 1); g.circle (cx, cy + 1.2 * sc, r - 8 * sc);
    ann (cx, cy, r - 1.2 * sc, r + 1.2 * sc, a0, a1, { 0, 0, 0 }, 0.45);
    const double sa = a0 + (a1 - a0) * t, c = a0 + (a1 - a0) * kc[k];
    if (std::abs (sa - c) > 0.001)
    {
        ann (cx, cy, r - 3.5 * sc, r + 3.5 * sc, std::min (c, sa), std::max (c, sa), th.ac, 0.2);
        ann (cx, cy, r - 1.5 * sc, r + 1.5 * sc, std::min (c, sa), std::max (c, sa), th.ac, 1);
    }
    g.set (0.98, 0.96, 0.95, hov ? 1 : 0.9);
    bar (cx + std::sin (sa) * r * 0.2, cy - std::cos (sa) * r * 0.2, cx + std::sin (sa) * (r - 7 * sc), cy - std::cos (sa) * (r - 7 * sc),
         std::max (1.5, 2.2 * sc));
    text (kx[k], ky[k] + krad + 29, valueText (k, get (k)), 2, th.ac, 1, 1);
}

void AmbienceGui::holdButton (bool hov)
{
    const bool on = get (16) >= 0.5;
    const double xx = std::floor (gsx (kx[16] - 30)), yy = std::floor (gsy (ky[16] - 15)), ww = std::ceil (60 * sc), hh = std::ceil (30 * sc);
    const double rad = std::floor (15 * sc);
    frr (xx + 1, yy + 2, xx + ww + 1, yy + hh + 2, rad, { 0, 0, 0 }, 0.35);
    if (on)
    {
        frr (xx, yy, xx + ww, yy + hh, rad, th.ac, hov ? 1 : 0.92);
        text (kx[16], ky[16], "ON", 3, th.dk, 1, 1);
    }
    else
    {
        frr (xx, yy, xx + ww, yy + hh, rad, hov ? th.kh : th.kb, 1);
        bord (xx, yy, xx + ww, yy + hh, rad, std::max (1.0, std::floor (sc + 0.5)), th.pe, hov ? 0.8 : 0.5);
        text (kx[16], ky[16], "OFF", 3, th.t2, 1, 1);
    }
}

void AmbienceGui::lockIcon (bool hov)
{
    Gfx& g = *gfx;
    const bool on = lock;
    const double lkx = (kx[0] + kx[1]) * 0.5, lky = ky[0] + 43;
    const double cx = gsx (lkx), cy = gsy (lky);
    if (hov)
        frr (std::floor (gsx (lkx - 11)), std::floor (gsy (lky - 12)), std::floor (gsx (lkx - 11)) + std::ceil (22 * sc), std::floor (gsy (lky - 12)) + std::ceil (24 * sc),
             std::floor (5 * sc), th.hv, 0.9);
    const Rgb c = on ? th.ac : th.t3;
    const double lift = on ? 0 : 3.5, top = cy - (2.5 + lift) * sc;
    ann (cx, top, 2.8 * sc, 4.4 * sc, -1.5708, 1.5708, c, 1);
    g.set (c.r, c.g, c.b, 1);
    g.rect (std::floor (cx - 4.4 * sc), std::floor (top), std::ceil (1.6 * sc), std::ceil ((on ? 2.5 : 1.5) * sc));
    g.rect (std::floor (cx + 2.8 * sc), std::floor (top), std::ceil (1.6 * sc), std::ceil ((2.5 + lift) * sc) + 1);
    const double xx = std::floor (cx - 6 * sc), yy = std::floor (cy - 0.5 * sc);
    frr (xx, yy, xx + std::ceil (12 * sc), yy + std::ceil (9 * sc), std::floor (2 * sc), c, 1);
    g.set (th.pn.r, th.pn.g, th.pn.b, 1);
    g.rect (std::floor (cx - 0.8 * sc), std::floor (cy + 2.2 * sc), std::max (1.0, std::ceil (1.6 * sc)), std::ceil (3 * sc));
}

// Programs

void AmbienceGui::setValue (int k, float v)
{
    host.beginEdit (k);
    host.setParam (k, v);
    host.endEdit (k);
}

void AmbienceGui::load (int p)
{
    if (p < 0 || p >= bank.numPrograms) return;
    for (int k = 0; k < bank.numParams; ++k)
        if (! lockedParam (k)) host.beginEdit (k);
    for (int k = 0; k < bank.numParams; ++k)
        if (! lockedParam (k)) host.setParam (k, bank.programs[p].v[k]);
    for (int k = 0; k < bank.numParams; ++k)
        if (! lockedParam (k)) host.endEdit (k);
    prog = p;
    host.programChanged (p);
}

int AmbienceGui::currentProgram() const
{
    const int p = std::max (0, std::min (bank.numPrograms - 1, prog));
    for (int k = 0; k < bank.numParams; ++k)
        if (! lockedParam (k) && get (k) != bank.programs[p].v[k]) return -1;
    return p;
}

void AmbienceGui::thumb (double& y0, double& h) const
{
    const double H = ln * lrow;
    h = std::min (H, std::max (16.0, H * ln / std::max (1, nfl)));
    y0 = ly0 + (nfl > ln ? (H - h) * scr / (nfl - ln) : 0.0);
}

void AmbienceGui::filter()
{
    nfl = 0;
    for (int i = 0; i < bank.numPrograms && nfl < 1024; ++i)
        if ((cat == 0 && setOf (i) == set) || bank.programs[i].cat == cat) fl[nfl++] = i;
}

// Interaction

bool AmbienceGui::wantsTimer() const { return tid >= 0 && ! tipShown; }

bool AmbienceGui::update (const GuiInput& in)
{
    now = in.now;
    rawX = in.mouseX; rawY = in.mouseY;
    md = in.left;
    const bool press = md && ! lmd, rel = ! md && lmd;
    mx = (in.mouseX - ox) / sc; my = in.mouseY / sc;
    const bool dclk = press && now - lastClick < 0.3 && std::abs (mx - lcx) < 4 && std::abs (my - lcy) < 4;
    if (press) { lastClick = dclk ? -10 : now; lcx = mx; lcy = my; }
    bool changed = false;

    if (menu)
    {
        const int prevAuthor = menuAuthor, prevHover = menuHover;
        menuHover = -1;
        bool inside = false;
        if (menu == 1)
        {
            const int na = nvc - 1;
            int menuRow = 0;
            for (int a = 1; a < nvc; ++a) if (vc[a] == menuAuthor) menuRow = a;
            if (mx >= pbx + 28 && mx < pbx + 168 && my >= 48 && my < 48 + na * 22) { menuRow = (int) ((my - 48) / 22) + 1; menuAuthor = vc[menuRow]; inside = true; }
            if (menuAuthor > 0)
            {
                int n = 0;
                for (int i = 0; i < bank.numPrograms; ++i) n += bank.programs[i].cat == menuAuthor;
                double x0, top, cw; int cols, rows;
                menuGeom (n, menuRow, x0, top, cols, rows, cw);
                if (mx >= x0 && mx < x0 + cols * cw && my >= top && my < top + rows * 20)
                {
                    inside = true;
                    const int idx = (int) ((mx - x0) / cw) * rows + (int) ((my - top) / 20);
                    int c = 0;
                    for (int i = 0; i < bank.numPrograms; ++i)
                        if (bank.programs[i].cat == menuAuthor && c++ == idx) menuHover = i;
                }
            }
            if (press)
            {
                if (menuHover >= 0) load (menuHover);
                if (menuHover >= 0 || ! inside) menu = 0;
            }
        }
        else
        {
            const int t0 = noAuto() ? 1 : 0;
            if (mx >= 970 && mx < 1060 && my >= 44 && my < 44 + (kNumThemes - t0) * 22) { menuHover = (int) ((my - 44) / 22); inside = true; }
            if (press)
            {
                if (menuHover >= 0) { themeIndex = menuHover + t0; host.themeChanged (themeIndex); }
                menu = 0;
            }
        }
        lmd = md;
        return changed || menuAuthor != prevAuthor || menuHover != prevHover || press;
    }

    const int phk = hk, phc = hc, phl = hl;
    const bool phpb = hpb, phpl = hpl, phpr = hpr, phlk = hlk, phth = hth;
    hk = -1;
    for (int i = 0; i < bank.numParams; ++i)
    {
        if (! kl[i]) continue;
        if (i == 16) { if (std::abs (mx - kx[16]) <= 32 && std::abs (my - ky[16]) <= 17) hk = 16; }
        else if ((mx - kx[i]) * (mx - kx[i]) + (my - ky[i]) * (my - ky[i]) <= 27 * 27) hk = i;
    }
    if (drag == 1) hk = dk;
    hc = -1;
    for (int i = 0; i < (wide() ? 0 : nvc); ++i)
    {
        const double px = 26 + (i % 3) * 80, py = pillTop() + (i / 3) * 26;
        if (mx >= px && mx < px + 76 && my >= py && my < py + 22) hc = i;
    }
    const int phs = hs;
    hs = -1;
    if (bank.numSets > 1 && my >= 88 && my < 110 && mx >= 26 && mx < 266) hs = std::min (bank.numSets - 1, (int) ((mx - 26) / (240.0 / bank.numSets)));
    if (hs != phs) changed = true;
    ly0 = (int) pillTop() + (int) std::ceil (nvc / 3.0) * 26 + 8;
    ln = (designHeight() - 40 - ly0) / lrow;
    if (prog != lprog)
    {
        lprog = prog;
        if (setOf (std::max (0, std::min (bank.numPrograms - 1, prog))) != set)
        {
            set = setOf (std::max (0, std::min (bank.numPrograms - 1, prog)));
            cat = 0; visibleCats(); filter();
            ly0 = (int) pillTop() + (int) std::ceil (nvc / 3.0) * 26 + 8;
            ln = (designHeight() - 40 - ly0) / lrow;
        }
        int k = -1;
        for (int i = 0; i < nfl; ++i) if (fl[i] == lprog) k = i;
        if (k < 0) { cat = 0; filter(); k = lprog; }
        if (k < scr || k >= scr + ln) scr = k - ln / 2;
        changed = true;
    }
    scr = (int) clampd (scr, 0, std::max (0, nfl - ln));
    hl = -1;
    inList = ! wide() && mx >= 22 && mx < 268 && my >= ly0 && my < ly0 + ln * lrow;
    const bool phsb = hsb;
    hsb = nfl > ln && inList && mx >= 255;
    if (hsb != phsb) changed = true;
    if (inList && ! hsb && drag != 2)
    {
        const int i = (int) ((my - ly0) / lrow) + scr;
        if (i < nfl) hl = i;
    }
    hpb = mx >= pbx + 28 && mx <= pbx + 240 && my >= 18 && my <= 46;
    hpl = mx >= pbx && mx < pbx + 26 && my >= 18 && my <= 46;
    hpr = mx > pbx + 242 && mx <= pbx + 268 && my >= 18 && my <= 46;
    const double lkx = (kx[0] + kx[1]) * 0.5, lky = ky[0] + 43;
    hlk = mx >= lkx - 11 && mx <= lkx + 11 && my >= lky - 12 && my <= lky + 12;
    hth = mx >= 970 && mx <= 1046 && my >= 18 && my <= 42;

    if (press)
    {
        changed = true;
        if (hk >= 0)
        {
            if (hk == 16) setValue (16, get (16) >= 0.5f ? 0.0f : 1.0f);
            else if (dclk) setValue (hk, bank.programs[0].v[hk]);
            else
            {
                drag = 1; dk = hk; dy = in.mouseY; dt = get (hk);
                host.beginEdit (dk);
                host.setCursorHidden (true);
            }
        }
        else if (hs >= 0 && hs != set) { set = hs; cat = 0; scr = 0; visibleCats(); filter(); }
        else if (hc >= 0) { cat = vc[hc]; scr = 0; filter(); }
        else if (hsb)
        {
            double t0, th0;
            thumb (t0, th0);
            sbGrab = my >= t0 && my < t0 + th0 ? my - t0 : th0 * 0.5;
            drag = 2;
        }
        else if (hl >= 0) load (fl[hl]);
        else if (hpl || hpr)
        {
            const int n = bank.numPrograms;
            load (hpl ? (prog + n - 1) % n : (prog + 1) % n);
        }
        else if (hpb) { menu = 1; menuAuthor = bank.programs[std::max (0, std::min (bank.numPrograms - 1, prog))].cat; menuHover = -1; }
        else if (hlk) { lock = ! lock; host.lockChanged (lock); }
        else if (hth) { menu = 2; menuHover = -1; }
    }
    if (drag == 1 && md)
    {
        const float v = (float) clampd (dt + (dy - in.mouseY) * (in.ctrl ? 0.0005 : 0.005) / sc, 0, 1);
        if (v != get (dk)) { host.setParam (dk, v); changed = true; }
    }
    if (drag == 2 && md)
    {
        double t0, th0;
        thumb (t0, th0);
        const double span = ln * lrow - th0;
        const int ns = span > 0 ? (int) std::lround ((my - sbGrab - ly0) / span * (nfl - ln)) : 0;
        const int cs = (int) clampd (ns, 0, std::max (0, nfl - ln));
        if (cs != scr) { scr = cs; changed = true; }
    }
    if (rel && drag == 2) { drag = 0; changed = true; }
    if (rel && drag == 1)
    {
        host.endEdit (dk);
        host.setCursorHidden (false);
        drag = 0;
        changed = true;
    }
    if (in.wheel != 0 && drag == 0)
    {
        if (hk >= 0 && hk != 16)
        {
            setValue (hk, (float) clampd (get (hk) + (in.wheel > 0 ? 1 : -1) * (in.ctrl ? 0.001 : 0.01), 0, 1));
            changed = true;
        }
        else if (inList)
        {
            scr = (int) clampd (scr - (in.wheel > 0 ? 3 : -3), 0, std::max (0, nfl - ln));
            changed = true;
        }
    }

    const int ntid = hk >= 0 ? hk : hl >= 0 ? 30 : hc >= 0 ? 31 : hth ? 32 : hlk ? 33 : -1;
    if (ntid != tlast || md || drag > 0 || in.wheel != 0) { tlast = ntid; tt0 = now; }
    tid = ntid;
    const bool show = tid >= 0 && ! md && drag == 0 && now - tt0 >= 0.6;
    if (show != tipShown || (show && changed)) changed = true;
    tipShown = show;

    lmd = md;
    return changed || hk != phk || hc != phc || hl != phl || hpb != phpb || hpl != phpl || hpr != phpr || hlk != phlk || hth != phth;
}

// Drawing

void AmbienceGui::drawStatic()
{
    Gfx& g = *gfx;
    const double gh = std::max (1, g.height());
    g.gradrect (0, 0, g.width(), g.height(), th.bg0.r, th.bg0.g, th.bg0.b, 1, 0, 0, 0, 0, (th.bg1.r - th.bg0.r) / gh,
                (th.bg1.g - th.bg0.g) / gh, (th.bg1.b - th.bg0.b) / gh, 0);
    title (0, 24, 44, 26, th.ti);
    title (1, 24 + titleWidth (0, 26) + 14, 44, 13, th.su);
    text (958, 30, bank.credit, 5, th.t3, 1, 2);
    const int H = designHeight();
    if (! wide()) panel (14, 62, 262, H - 76, "PROGRAMS");
    panel (wx (286), 62, wx (1046) - wx (286), 178, "");
    panel (wx (286), 248, wx (1046) - wx (286), H - 262, "");
    section (wx (300), wx (712), 80, "DECAY TIME");
    section (wx (732), wx (1032), 80, "OUTPUT EQ");
    section (wx (300), wx (658), 272, "REVERB");
    section (wx (672), wx (1032), 272, "OUTPUT");
    section (wx (300), wx (552), 402, "DAMPING");
    section (wx (572), wx (836), 402, "TONE");
    section (wx (852), wx (1032), 402, "GATE");
    for (int i = 0; i < bank.numParams; ++i)
    {
        if (! kl[i]) continue;
        if (i != 16)
            for (int j = 0; j < 11; ++j)
            {
                const double a = (-140 + 28 * j) * kPi / 180;
                g.set (th.t3.r, th.t3.g, th.t3.b, j == 0 || j == 10 || j == 5 ? 0.85 : 0.45);
                bar (gsx (kx[i]) + std::sin (a) * (krad + 5) * sc, gsy (ky[i]) - std::cos (a) * (krad + 5) * sc,
                     gsx (kx[i]) + std::sin (a) * (krad + 9) * sc, gsy (ky[i]) - std::cos (a) * (krad + 9) * sc, std::max (1.0, 1.3 * sc));
            }
        text (kx[i], ky[i] + krad + 15, kl[i], 1, th.t1, 1, 1);
    }
}

void AmbienceGui::drawDynamic()
{
    Gfx& g = *gfx;
    cur = currentProgram();
    const double lw = std::max (1.0, std::floor (sc + 0.4));
    for (int i = 0; i < bank.numParams; ++i)
    {
        if (! kl[i]) continue;
        if (i == 16) holdButton (hk == 16);
        else knob (i, hk == i);
    }
    lockIcon (hlk);

    double xx = std::floor (gsx (pbx)), yy = std::floor (gsy (18)), ww = std::ceil (268 * sc), hh = std::ceil (28 * sc);
    frr (xx, yy, xx + ww, yy + hh, std::floor (14 * sc), th.bx, 0.95);
    bord (xx, yy, xx + ww, yy + hh, std::floor (14 * sc), std::max (1.0, std::floor (sc + 0.5)), th.pe, hpb || menu == 1 ? 0.9 : 0.5);
    for (int i = 0; i < 2; ++i)
    {
        const double ax = gsx (i ? pbx + 255 : pbx + 13), ay = gsy (32), as = 4.5 * sc;
        const Rgb c = (i ? hpr : hpl) ? th.ac : th.t2;
        g.set (c.r, c.g, c.b, 1);
        if (i) g.triangle (ax - as * 0.7, ay - as, ax - as * 0.7, ay + as, ax + as * 0.9, ay);
        else g.triangle (ax + as * 0.7, ay - as, ax + as * 0.7, ay + as, ax - as * 0.9, ay);
    }
    g.set (th.pe.r, th.pe.g, th.pe.b, 0.5);
    g.rect (std::floor (gsx (pbx + 27)), std::floor (gsy (22)), lw, std::ceil (20 * sc));
    g.rect (std::floor (gsx (pbx + 241)), std::floor (gsy (22)), lw, std::ceil (20 * sc));
    const int p = std::max (0, std::min (bank.numPrograms - 1, prog));
    std::string pn = std::string (bank.cats[bank.programs[p].cat]) + "  \xc2\xb7  " + bank.programs[p].name + (cur < 0 ? " *" : "");
    text (pbx + 134, 32, pn, 6, th.t1, 1, 1);

    xx = std::floor (gsx (970)); yy = std::floor (gsy (18)); ww = std::ceil (76 * sc); hh = std::ceil (24 * sc);
    frr (xx, yy, xx + ww, yy + hh, std::floor (12 * sc), th.bx, 0.9);
    bord (xx, yy, xx + ww, yy + hh, std::floor (12 * sc), std::max (1.0, std::floor (sc + 0.5)), th.pe, hth || menu == 2 ? 0.9 : 0.45);
    g.set (th.ac.r, th.ac.g, th.ac.b, 1); g.circle (gsx (984), gsy (30), 4.5 * sc);
    text (994, 30, kThemeNames[themeIndex > 0 && themeIndex < kNumThemes ? themeIndex : noAuto() ? 1 : 0], 5, th.t2, 1, 0);

    if (bank.numSets > 1)
    {
        xx = std::floor (gsx (26)); yy = std::floor (gsy (88)); ww = std::ceil (240 * sc); hh = std::ceil (22 * sc);
        frr (xx, yy, xx + ww, yy + hh, std::floor (11 * sc), th.bx, 0.95);
        bord (xx, yy, xx + ww, yy + hh, std::floor (11 * sc), std::max (1.0, std::floor (sc + 0.5)), th.pe, 0.45);
        const double sw = 240.0 / bank.numSets;
        for (int i = 0; i < bank.numSets; ++i)
        {
            const double sx = 26 + i * sw;
            if (i == set)
            {
                const double qx = std::floor (gsx (sx + 2)), qy = std::floor (gsy (90));
                frr (qx, qy, qx + std::ceil ((sw - 4) * sc), qy + std::ceil (18 * sc), std::floor (9 * sc), th.a2, 0.95);
                text (sx + sw * 0.5, 99, bank.setNames[i], 1, th.dk, 1, 1);
            }
            else text (sx + sw * 0.5, 99, bank.setNames[i], 1, th.t2, hs == i ? 1 : 0.8, 1);
        }
    }
    char buf[64];
    if (! wide())
    {
    for (int i = 0; i < nvc; ++i)
    {
        const int c = vc[i];
        const double px = 26 + (i % 3) * 80, py = pillTop() + (i / 3) * 26;
        xx = std::floor (gsx (px)); yy = std::floor (gsy (py)); ww = std::ceil (76 * sc); hh = std::ceil (22 * sc);
        if (c == cat)
        {
            frr (xx, yy, xx + ww, yy + hh, std::floor (11 * sc), th.ac, 0.95);
            text (px + 38, py + 11, bank.cats[c], 5, th.dk, 1, 1);
        }
        else
        {
            frr (xx, yy, xx + ww, yy + hh, std::floor (11 * sc), hc == i ? th.hv : th.bx, 0.95);
            bord (xx, yy, xx + ww, yy + hh, std::floor (11 * sc), std::max (1.0, std::floor (sc + 0.5)), th.pe, 0.35);
            text (px + 38, py + 11, bank.cats[c], 5, th.t2, 1, 1);
        }
    }
    xx = std::floor (gsx (22)); yy = std::floor (gsy (ly0 - 4)); ww = std::ceil (246 * sc); hh = std::ceil ((ln * lrow + 8) * sc);
    frr (xx, yy, xx + ww, yy + hh, std::floor (6 * sc), th.bx, 0.9);
    for (int i = 0; i < std::min (ln, nfl - scr); ++i)
    {
        const int q = fl[i + scr];
        const double py = ly0 + i * lrow;
        xx = std::floor (gsx (26)); yy = std::floor (gsy (py + 1)); ww = std::ceil (232 * sc); hh = std::ceil ((lrow - 2) * sc);
        if (q == prog)
        {
            frr (xx, yy, xx + ww, yy + hh, std::floor (4 * sc), th.ac, cur < 0 ? 0.55 : 0.9);
            text (34, py + lrow * 0.5, bank.programs[q].name, 4, th.dk, 1, 0);
            if (cat == 0) text (252, py + lrow * 0.5, bank.cats[bank.programs[q].cat], 5, th.dk, 0.8, 2);
        }
        else
        {
            if (hl == i + scr) frr (xx, yy, xx + ww, yy + hh, std::floor (4 * sc), th.hv, 0.9);
            text (34, py + lrow * 0.5, bank.programs[q].name, 4, th.t1, 1, 0);
            if (cat == 0) text (252, py + lrow * 0.5, bank.cats[bank.programs[q].cat], 5, th.t3, 1, 2);
        }
    }
    if (nfl > ln)
    {
        double sb0, sbh;
        thumb (sb0, sbh);
        const bool hot = hsb || drag == 2;
        xx = std::floor (gsx (hot ? 260 : 261)); yy = std::floor (gsy (sb0));
        frr (xx, yy, xx + std::ceil ((hot ? 6 : 4) * sc), yy + std::ceil (sbh * sc), std::floor ((hot ? 3 : 2) * sc), hot ? th.t2 : th.t3, hot ? 0.9 : 0.7);
    }
    if (cat == 0 && bank.numSets <= 1) std::snprintf (buf, sizeof buf, "%d factory programs", bank.numPrograms);
    else std::snprintf (buf, sizeof buf, "%d programs", nfl);
    text (145, designHeight() - 24, buf, 5, th.t3, 1, 1);
    }

    const double fs = host.sampleRate() > 0 ? host.sampleRate() : 48000;
    const double gx0 = wx (336), gx1 = wx (704), gy0 = 96, gy1 = 214;
    xx = std::floor (gsx (gx0)); yy = std::floor (gsy (gy0)); ww = std::ceil ((gx1 - gx0) * sc); hh = std::ceil ((gy1 - gy0) * sc);
    frr (xx - 2, yy - 2, xx + ww + 2, yy + hh + 2, std::floor (5 * sc), th.bx, 0.9);
    for (int d = 1; d <= 3; ++d)
        for (int j = 1; j <= 9; ++j)
        {
            const double f = j * std::pow (10, d);
            if (f < 20 || f > 20000) continue;
            const double x = gx0 + (gx1 - gx0) * std::log10 (f / 20) / 3;
            g.set (th.pe.r, th.pe.g, th.pe.b, j == 1 ? 0.35 : 0.12);
            g.rect (std::floor (gsx (x)), std::floor (gsy (gy0)), lw, std::ceil ((gy1 - gy0) * sc));
        }
    text (gx0 + (gx1 - gx0) * std::log10 (5.0) / 3, gy1 + 11, "100", 5, th.t3, 1, 1);
    text (gx0 + (gx1 - gx0) * std::log10 (50.0) / 3, gy1 + 11, "1k", 5, th.t3, 1, 1);
    text (gx0 + (gx1 - gx0) * std::log10 (500.0) / 3, gy1 + 11, "10k", 5, th.t3, 1, 1);
    for (int i = 0; i < 4; ++i)
    {
        const double t = 0.1 * std::pow (10, i);
        const double y = gy1 - (gy1 - gy0) * (std::log10 (t) + 1.5) / 3.5;
        if (y < gy0 || y > gy1) continue;
        g.set (th.pe.r, th.pe.g, th.pe.b, 0.3);
        g.rect (std::floor (gsx (gx0)), std::floor (gsy (y)), std::ceil ((gx1 - gx0) * sc), lw);
        text (gx0 - 6, y, i == 0 ? "0.1 s" : i == 1 ? "1 s" : i == 2 ? "10 s" : "100 s", 5, th.t3, 1, 2);
    }
    const int np = 160;
    double cv[160], cy[160];
    decay (np, fs, cv);
    for (int i = 0; i < np; ++i)
    {
        const double t = get (16) >= 0.5 ? 1000 : cv[i];
        cy[i] = clampd (gy1 - (gy1 - gy0) * (std::log10 (std::max (0.03, std::min (t, 100.0))) + 1.5) / 3.5, gy0, gy1);
    }
    for (int i = 0; i < np - 1; ++i)
    {
        const double x = gx0 + (gx1 - gx0) * i / (np - 1), x2 = gx0 + (gx1 - gx0) * (i + 1) / (np - 1);
        const int xa = (int) std::floor (gsx (x)), xb = (int) std::floor (gsx (x2));
        for (int j = xa; j < xb; ++j)
        {
            const double y = cy[i] + (cy[i + 1] - cy[i]) * (j - xa) / std::max (1, xb - xa);
            const double hgt = std::max (0.0, gsy (gy1) - gsy (y));
            g.gradrect (j, gsy (y), 1, hgt, th.ac.r, th.ac.g, th.ac.b, 0.32, 0, 0, 0, 0, 0, 0, 0, -0.3 / std::max (1.0, hgt));
        }
        g.set (th.ac.r, th.ac.g, th.ac.b, 1);
        bar (gsx (x), gsy (cy[i]), gsx (x2), gsy (cy[i + 1]), std::max (1.5, 2 * sc));
    }
    for (int i = 0; i < 2; ++i)
    {
        const double f = i ? 500 * std::pow (44, get (5)) : 25 * std::pow (40, get (3));
        const double x = gx0 + (gx1 - gx0) * clampd (std::log10 (f / 20) / 3, 0, 1);
        double y = gy0 + 4;
        for (int n = 0; n < (int) ((gy1 - gy0) / 6); ++n, y += 6)
        {
            g.set (th.a2.r, th.a2.g, th.a2.b, 0.7);
            g.rect (std::floor (gsx (x)), std::floor (gsy (y)), lw, std::ceil (3 * sc));
        }
    }
    text (gx1 - 8, gy0 + 10, "Time  " + valueText (2, get (2)), 1, th.t1, 1, 2);
    std::snprintf (buf, sizeof buf, "%d lines", 2 * (1 + (int) (get (8) * 63.0 + 0.5)));
    text (gx1 - 8, gy0 + 25, buf, 5, th.t2, 1, 2);
    if (get (16) >= 0.5) text (gx0 + 10, gy0 + 10, "HOLD: infinite decay", 1, th.ac, 1, 0);

    const double ex0 = wx (766), ex1 = wx (1022), ey0 = 96, ey1 = 214;
    xx = std::floor (gsx (ex0)); yy = std::floor (gsy (ey0)); ww = std::ceil ((ex1 - ex0) * sc); hh = std::ceil ((ey1 - ey0) * sc);
    frr (xx - 2, yy - 2, xx + ww + 2, yy + hh + 2, std::floor (5 * sc), th.bx, 0.9);
    for (int d = 1; d < 3; ++d)
    {
        const double x = ex0 + (ex1 - ex0) * d / 3;
        g.set (th.pe.r, th.pe.g, th.pe.b, 0.35);
        g.rect (std::floor (gsx (x)), std::floor (gsy (ey0)), lw, std::ceil ((ey1 - ey0) * sc));
    }
    text (ex0 + (ex1 - ex0) * std::log10 (5.0) / 3, ey1 + 11, "100", 5, th.t3, 1, 1);
    text (ex0 + (ex1 - ex0) * std::log10 (50.0) / 3, ey1 + 11, "1k", 5, th.t3, 1, 1);
    text (ex0 + (ex1 - ex0) * std::log10 (500.0) / 3, ey1 + 11, "10k", 5, th.t3, 1, 1);
    for (int i = 0; i < 4; ++i)
    {
        const int db = 12 - 12 * i;
        const double y = ey0 + (ey1 - ey0) * (12 - db) / 48;
        g.set (th.pe.r, th.pe.g, th.pe.b, db == 0 ? 0.55 : 0.22);
        g.rect (std::floor (gsx (ex0)), std::floor (gsy (y)), std::ceil ((ex1 - ex0) * sc), lw);
        std::snprintf (buf, sizeof buf, "%+d", db);
        text (ex0 - 6, y, buf, 5, th.t3, 1, 2);
    }
    const int ne = 120;
    double ec[120];
    const double y0 = ey0 + (ey1 - ey0) * 12 / 48;
    for (int i = 0; i < ne; ++i)
        ec[i] = clampd (ey0 + (ey1 - ey0) * (12 - shelfDb (20 * std::pow (1000, (double) i / (ne - 1)), fs)) / 48, ey0, ey1);
    for (int i = 0; i < ne - 1; ++i)
    {
        const double x = ex0 + (ex1 - ex0) * i / (ne - 1), x2 = ex0 + (ex1 - ex0) * (i + 1) / (ne - 1);
        const int xa = (int) std::floor (gsx (x)), xb = (int) std::floor (gsx (x2));
        for (int j = xa; j < xb; ++j)
        {
            const double y = ec[i] + (ec[i + 1] - ec[i]) * (j - xa) / std::max (1, xb - xa);
            g.set (th.a2.r, th.a2.g, th.a2.b, 0.22);
            if (y < y0) g.rect (j, std::floor (gsy (y)), 1, std::max (1.0, std::floor (gsy (y0)) - std::floor (gsy (y))));
            else g.rect (j, std::floor (gsy (y0)), 1, std::max (1.0, std::floor (gsy (y)) - std::floor (gsy (y0))));
        }
        g.set (th.a2.r, th.a2.g, th.a2.b, 1);
        bar (gsx (x), gsy (ec[i]), gsx (x2), gsy (ec[i + 1]), std::max (1.5, 2 * sc));
    }
}

void AmbienceGui::drawMenus()
{
    if (! menu) return;
    const double bw = std::max (1.0, std::floor (sc + 0.5));
    auto box = [&] (double x, double y, double w, double h) {
        const double xx = std::floor (gsx (x)), yy = std::floor (gsy (y)), ww = std::ceil (w * sc), hh = std::ceil (h * sc);
        frr (xx + 2, yy + 4, xx + ww + 2, yy + hh + 4, std::floor (7 * sc), { 0, 0, 0 }, 0.45);
        frr (xx, yy, xx + ww, yy + hh, std::floor (7 * sc), th.bg1, 0.98);
        bord (xx, yy, xx + ww, yy + hh, std::floor (7 * sc), bw, th.pe, 0.6);
    };
    auto row = [&] (double x, double y, double w, double h, const std::string& s, bool hov, bool sel, bool arrow) {
        if (hov || sel)
        {
            const double xx = std::floor (gsx (x + 3)), yy = std::floor (gsy (y + 1));
            frr (xx, yy, xx + std::ceil ((w - 6) * sc), yy + std::ceil ((h - 2) * sc), std::floor (4 * sc), sel ? th.ac : th.hv, sel ? 0.9 : 0.95);
        }
        text (x + 12, y + h * 0.5, s, 4, sel ? th.dk : th.t1, 1, 0);
        if (arrow)
        {
            const double ax = gsx (x + w - 12), ay = gsy (y + h * 0.5), as = 3.5 * sc;
            const Rgb c = sel ? th.dk : th.t2;
            gfx->set (c.r, c.g, c.b, 1);
            gfx->triangle (ax - as * 0.6, ay - as, ax - as * 0.6, ay + as, ax + as * 0.8, ay);
        }
    };
    if (menu == 1)
    {
        const int na = nvc - 1;
        int menuRow = 0;
        box (pbx + 28, 48, 140, na * 22);
        for (int a = 1; a <= na; ++a)
        {
            row (pbx + 28, 48 + (a - 1) * 22, 140, 22, bank.cats[vc[a]], false, vc[a] == menuAuthor, true);
            if (vc[a] == menuAuthor) menuRow = a;
        }
        if (menuAuthor > 0 && menuRow > 0)
        {
            int n = 0;
            for (int i = 0; i < bank.numPrograms; ++i) n += bank.programs[i].cat == menuAuthor;
            double x0, top, cw; int cols, rows;
            menuGeom (n, menuRow, x0, top, cols, rows, cw);
            box (x0, top, cols * cw, rows * 20);
            int c = 0;
            for (int i = 0; i < bank.numPrograms; ++i)
                if (bank.programs[i].cat == menuAuthor)
                {
                    const double rx = x0 + (c / rows) * cw, ry = top + (c % rows) * 20;
                    row (rx, ry, cw, 20, bank.programs[i].name, i == menuHover, false, false);
                    if (i == cur)
                    {
                        gfx->set (th.ac.r, th.ac.g, th.ac.b, 1);
                        gfx->circle (gsx (rx + cw - 14), gsy (ry + 10), 3 * sc);
                    }
                    ++c;
                }
        }
    }
    else
    {
        const int t0 = noAuto() ? 1 : 0;
        const int cur = themeIndex > 0 && themeIndex < kNumThemes ? themeIndex : t0;
        box (970, 44, 90 - 4, (kNumThemes - t0) * 22);
        for (int i = t0; i < kNumThemes; ++i) row (970, 44 + (i - t0) * 22, 86, 22, kThemeNames[i], i - t0 == menuHover, i == cur, false);
    }
}

void AmbienceGui::drawTip()
{
    if (! tipShown || menu) return;
    Gfx& g = *gfx;
    const std::string s = tipText (tid);
    if (s.empty()) return;
    double tw, tht;
    g.useFont (4); g.measure (s, tw, tht);
    const double tpw = tw + std::floor (16 * sc), tph = tht + std::floor (10 * sc);
    double tpx = rawX + std::floor (14 * sc), tpy = rawY + std::floor (20 * sc);
    if (tpx + tpw > g.width() - 2) tpx = std::max (2.0, g.width() - 2 - tpw);
    if (tpy + tph > g.height() - 2) tpy = std::max (2.0, rawY - std::floor (8 * sc) - tph);
    frr (tpx + 2, tpy + 3, tpx + tpw + 2, tpy + tph + 3, std::floor (5 * sc), { 0, 0, 0 }, 0.35);
    frr (tpx, tpy, tpx + tpw, tpy + tph, std::floor (5 * sc), th.bg1, 0.97);
    bord (tpx, tpy, tpx + tpw, tpy + tph, std::floor (5 * sc), std::max (1.0, std::floor (sc + 0.5)), th.pe, 0.6);
    g.set (th.t1.r, th.t1.g, th.t1.b, 1);
    g.x = tpx + std::floor (8 * sc); g.y = tpy + std::floor (5 * sc);
    g.drawString (s);
}

void AmbienceGui::draw (Gfx& g, int width, int height)
{
    gfx = &g;
    if (g.width() != width || g.height() != height) g.resize (width, height);
    sc = std::max (0.45, std::min (width / (double) kWidth, height / (double) designHeight()));
    ox = std::floor ((width - kWidth * sc) * 0.5);
    const int key = (int) std::lround (sc * 10000);
    if (key != fontScaleKey)
    {
        fontScaleKey = key;
        g.setFont (1, 12 * sc, true);
        g.setFont (2, 12 * sc, false);
        g.setFont (3, 13 * sc, true);
        g.setFont (4, 12 * sc, false);
        g.setFont (5, 11 * sc, false);
        g.setFont (6, 14 * sc, true);
    }
    const int t = effectiveTheme();
    if (t != thl) { applyTheme (t); thl = t; cw0 = -1; }
    if (width != cw0 || height != ch0)
    {
        cw0 = width; ch0 = height;
        g.setImage (22, width, height);
        g.setDest (22);
        drawStatic();
        g.setDest (-1);
    }
    ly0 = (int) pillTop() + (int) std::ceil (nvc / 3.0) * 26 + 8;
    ln = (designHeight() - 40 - ly0) / lrow;
    g.blit (22);
    drawDynamic();
    drawMenus();
    drawTip();
}

}
