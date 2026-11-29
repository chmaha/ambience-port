#pragma once

#include <cmath>
#include <cstdio>
#include <string>


namespace ambience
{

inline std::string fmt (const char* f, double v)
{
    char buf[64];
    std::snprintf (buf, sizeof buf, f, v);
    return buf;
}

inline std::string freqText (double f) { return f < 1000 ? fmt ("%.0f Hz", f) : fmt ("%.2f kHz", f / 1000); }

inline std::string paramText (int k, double v)
{
    if (k == 0 || k == 1)
    {
        double gg = 2 * std::pow (v, 2.5);
        if (gg <= 0) return "-inf dB";
        gg = 20 * std::log10 (gg);
        return fmt ("%.1f dB", std::abs (gg) < 0.05 ? 0 : gg);
    }
    if (k == 2)
    {
        const double ms = 100 * std::pow (200, v);
        return ms >= 1000 ? fmt ("%.2f s", ms / 1000) : fmt ("%.0f ms", ms);
    }
    if (k == 3) return freqText (25 * std::pow (40, v));
    if (k == 5) return freqText (500 * std::pow (44, v));
    if (k == 11) return freqText (25 * std::pow (240, v));
    if (k == 13) return freqText (250 * std::pow (88, v));
    if (k == 4 || k == 6) return fmt ("%.0f %%", 10 * std::pow (40, v));
    if (k == 7 || k == 8 || k == 9 || k == 20) return fmt ("%.0f %%", 100 * v);
    if (k == 10) return fmt ("%.1f ms", 500 * v * v);
    if (k == 12 || k == 14) { const double gg = -18 + 24 * v; return fmt ("%+.1f dB", std::abs (gg) < 0.05 ? 0 : gg); }
    if (k == 15) return fmt ("%.0f", std::floor (1000 * v));
    if (k == 16) return v >= 0.5 ? "ON" : "OFF";
    if (k == 17) return fmt ("%.0f", 100 * v * v);
    return fmt ("%.0f ms", 10 + 1490 * v);
}

}
