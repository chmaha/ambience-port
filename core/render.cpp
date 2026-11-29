#include "ambience.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

static bool readWav (const char* path, std::vector<float>& data, int& ch, int& rate)
{
    FILE* f = std::fopen (path, "rb");
    if (! f) return false;
    char id[4]; uint32_t size;
    if (std::fread (id, 1, 4, f) != 4 || std::fread (&size, 4, 1, f) != 1 || std::fread (id, 1, 4, f) != 4)
    {
        std::fclose (f);
        return false;
    }
    uint16_t fmt = 0, bits = 0;
    ch = 0;
    while (std::fread (id, 1, 4, f) == 4 && std::fread (&size, 4, 1, f) == 1)
    {
        if (! std::memcmp (id, "fmt ", 4))
        {
            std::vector<uint8_t> b (size);
            if (std::fread (b.data(), 1, size, f) != size) break;
            std::memcpy (&fmt, &b[0], 2);
            uint16_t c; uint32_t r;
            std::memcpy (&c, &b[2], 2); std::memcpy (&r, &b[4], 4); std::memcpy (&bits, &b[14], 2);
            if (fmt == 0xfffe) std::memcpy (&fmt, &b[24], 2);
            ch = c; rate = (int) r;
        }
        else if (! std::memcmp (id, "data", 4))
        {
            if (fmt != 3 || bits != 32) { std::fclose (f); return false; }
            data.resize (size / 4);
            if (std::fread (data.data(), 4, data.size(), f) != data.size()) data.clear();
            break;
        }
        else
            std::fseek (f, size + (size & 1), SEEK_CUR);
    }
    std::fclose (f);
    return ch > 0;
}

static void writeWav (const char* path, const std::vector<float>& d, int ch, int rate)
{
    FILE* f = std::fopen (path, "wb");
    const uint32_t bytes = (uint32_t) (d.size() * 4);
    auto u32 = [f] (uint32_t v) { std::fwrite (&v, 4, 1, f); };
    auto u16 = [f] (uint16_t v) { std::fwrite (&v, 2, 1, f); };
    std::fwrite ("RIFF", 1, 4, f); u32 (36 + bytes); std::fwrite ("WAVE", 1, 4, f);
    std::fwrite ("fmt ", 1, 4, f); u32 (16); u16 (3); u16 ((uint16_t) ch); u32 ((uint32_t) rate);
    u32 ((uint32_t) (rate * ch * 4)); u16 ((uint16_t) (ch * 4)); u16 (32);
    std::fwrite ("data", 1, 4, f); u32 (bytes);
    std::fwrite (d.data(), 4, d.size(), f);
    std::fclose (f);
}

static bool loadProgram (const std::string& path, int program, ambience::Reverb& fx)
{
    std::ifstream in (path);
    std::string line;
    while (std::getline (in, line))
    {
        std::vector<std::string> cols;
        std::stringstream ss (line);
        std::string c;
        while (std::getline (ss, c, '\t')) cols.push_back (c);
        if (cols.size() < 2 + ambience::kNumParams || std::atoi (cols[0].c_str()) != program) continue;
        for (int i = 0; i < ambience::kNumParams; ++i)
            fx.setParameter (i, (float) std::atof (cols[2 + i].c_str()));
        return true;
    }
    return false;
}

int main (int argc, char** argv)
{
    if (argc < 2 || std::string (argv[1]) != "render")
    {
        std::fprintf (stderr, "render render --out out.wav [--in in.wav | --impulse L|R|LR] [--sr 48000] [--seconds 4]\n"
                              "       [--tail 4] [--preroll 0.5] [--program n --programs file.tsv] [--set index=value ...]\n"
                              "       [--block 512] [--at frame:index=value ...]\n");
        return 2;
    }
    std::string inPath, outPath, impulse, programs = "data/programs.tsv";
    double rate = 48000, seconds = 4.0, tail = 4.0, preroll = 0.5;
    int program = -1, block = 512;
    std::vector<std::pair<int, float>> sets;
    struct Event { size_t frame; int index; float value; };
    std::vector<Event> events;
    for (int i = 2; i < argc; ++i)
    {
        std::string a = argv[i];
        auto next = [&] { return i + 1 < argc ? std::string (argv[++i]) : std::string(); };
        if (a == "--in") inPath = next();
        else if (a == "--out") outPath = next();
        else if (a == "--impulse") impulse = next();
        else if (a == "--sr") rate = std::atof (next().c_str());
        else if (a == "--seconds") seconds = std::atof (next().c_str());
        else if (a == "--tail") tail = std::atof (next().c_str());
        else if (a == "--program") program = std::atoi (next().c_str());
        else if (a == "--programs") programs = next();
        else if (a == "--block") block = std::atoi (next().c_str());
        else if (a == "--preroll") preroll = std::atof (next().c_str());
        else if (a == "--set")
        {
            std::string kv = next();
            const size_t eq = kv.find ('=');
            sets.push_back ({ std::atoi (kv.substr (0, eq).c_str()), (float) std::atof (kv.substr (eq + 1).c_str()) });
        }
        else if (a == "--at")
        {
            std::string kv = next();
            const size_t colon = kv.find (':'), eq = kv.find ('=');
            events.push_back ({ (size_t) std::atoll (kv.substr (0, colon).c_str()),
                                std::atoi (kv.substr (colon + 1, eq - colon - 1).c_str()),
                                (float) std::atof (kv.substr (eq + 1).c_str()) });
        }
        else { std::fprintf (stderr, "unknown option %s\n", a.c_str()); return 2; }
    }

    ambience::Reverb fx;
    fx.setSampleRate (rate);
    if (program >= 0 && ! loadProgram (programs, program, fx))
    {
        std::fprintf (stderr, "program %d not found in %s\n", program, programs.c_str());
        return 1;
    }
    for (auto& s : sets) fx.setParameter (s.first, s.second);
    fx.resume();

    std::vector<float> in;
    int inCh = 2, inRate = (int) rate;
    size_t frames;
    if (! inPath.empty())
    {
        if (! readWav (inPath.c_str(), in, inCh, inRate)) { std::fprintf (stderr, "cannot read %s\n", inPath.c_str()); return 1; }
        if (inRate != (int) rate) { std::fprintf (stderr, "input rate %d != --sr\n", inRate); return 1; }
        frames = in.size() / inCh + (size_t) (tail * rate);
    }
    else
    {
        frames = (size_t) (seconds * rate);
        in.assign (frames * 2, 0.0f);
        if (impulse == "L" || impulse.empty()) in[0] = 1.0f;
        if (impulse == "R") in[1] = 1.0f;
        if (impulse == "LR") in[0] = in[1] = 1.0f;
    }
    const size_t inFrames = in.size() / inCh;

    std::vector<float> il (block), ir (block), ol (block), orr (block), out (frames * 2);
    for (size_t pos = 0, pre = (size_t) (preroll * rate); pos < pre; pos += block)
    {
        const int n = (int) std::min<size_t> (block, pre - pos);
        std::fill (il.begin(), il.end(), 0.0f);
        std::fill (ir.begin(), ir.end(), 0.0f);
        fx.process (il.data(), ir.data(), ol.data(), orr.data(), n);
    }
    std::stable_sort (events.begin(), events.end(), [] (const Event& a, const Event& b) { return a.frame < b.frame; });
    size_t ev = 0;
    for (size_t pos = 0, n = 0; pos < frames; pos += n)
    {
        while (ev < events.size() && events[ev].frame <= pos)
        {
            fx.setParameter (events[ev].index, events[ev].value);
            ++ev;
        }
        size_t end = std::min<size_t> (pos + block, frames);
        if (ev < events.size()) end = std::min (end, events[ev].frame);
        n = end - pos;
        for (size_t i = 0; i < n; ++i)
        {
            const size_t fr = pos + i;
            il[i] = fr < inFrames ? in[fr * inCh] : 0.0f;
            ir[i] = fr < inFrames ? in[fr * inCh + std::min (1, inCh - 1)] : 0.0f;
        }
        fx.process (il.data(), ir.data(), ol.data(), orr.data(), (int) n);
        for (size_t i = 0; i < n; ++i)
        {
            out[(pos + i) * 2] = ol[i];
            out[(pos + i) * 2 + 1] = orr[i];
        }
    }
    writeWav (outPath.c_str(), out, 2, (int) rate);
    return 0;
}
