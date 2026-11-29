#include "ambience.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace ambience
{

namespace
{

const double kPi = 3.14159265358979323846;
const double kWarpPi = 3.141592;

class Twister
{
public:
    explicit Twister (uint32_t seed)
    {
        mt[0] = seed;
        for (int i = 1; i < 624; ++i)
            mt[i] = 69069u * mt[i - 1];
        uint32_t x = 373737;
        for (int i = 1; i < 624; ++i)
        {
            mt[i] ^= x;
            x = x * 5531u + 81547u;
            x ^= (x << 19) ^ (x >> 9);
        }
    }

    uint32_t next()
    {
        if (index >= 624)
        {
            for (int k = 0; k < 624; ++k)
            {
                const uint32_t y = (mt[k] & 0x80000000u) | (mt[(k + 1) % 624] & 0x7fffffffu);
                mt[k] = mt[(k + 397) % 624] ^ (y >> 1) ^ ((y & 1u) ? 0x9908b0dfu : 0u);
            }
            index = 0;
        }
        uint32_t y = mt[index++];
        y ^= y >> 11;
        y ^= (y << 7) & 0x9d2c5680u;
        y ^= (y << 15) & 0xefc60000u;
        y ^= y >> 18;
        return y;
    }

private:
    uint32_t mt[624];
    int index = 624;
};

bool isPrime (int n)
{
    if (n < 2) return false;
    for (int i = 2; (int64_t) i * i <= n; ++i)
        if (n % i == 0) return false;
    return true;
}

double ampOf (float v) { return 2.0 * std::pow ((double) v, 2.5); }
double timeOf (float v) { return 0.1 * std::pow (200.0, (double) v); }
double multOf (float v) { return 0.1 * std::pow (40.0, (double) v); }

double warp (double f, double sr) { return std::tan (kWarpPi * std::min (f, 0.49 * sr) / sr); }

double shape (double a, double b)
{
    if (std::abs (a - b) < 1e-12) return 1.0;
    const double gm = std::exp (a), gb = std::exp (b);
    const double x = std::exp (-2.0 * std::sqrt (a * b));
    return std::sqrt ((gm * gm - x) / (x - gb * gb));
}

void setSection (double& b0, double& b1, double& a1, double t, double r, double ap)
{
    const double az = r * ap;
    const double a0 = 1.0 + ap * t;
    b0 = (1.0 + az * t) / a0;
    b1 = (az * t - 1.0) / a0;
    a1 = (ap * t - 1.0) / a0;
}

void setShelf (double& b0, double& b1, double& a1, bool low, double fc, double gainDb, double sr)
{
    const double g = std::pow (10.0, gainDb / 20.0);
    const double t = warp (fc, sr);
    const double r = std::sqrt (g);
    const double nz = low ? t * r : t / r;
    const double np = low ? t / r : t * r;
    const double k = low ? 1.0 : g;
    const double a0 = 1.0 + np;
    b0 = k * (1.0 + nz) / a0;
    b1 = k * (nz - 1.0) / a0;
    a1 = (np - 1.0) / a0;
}

}

Reverb::Reverb()
{
    const float defaults[kNumParams] = { 0.0f, 0.757858f, 0.795465f, 0.962127f, 0.303018f, 0.424238f, 0.181829f,
                                         0.772729f, 1.0f, 1.0f, 0.143925f, 0.204535f, 0.590899f, 0.780297f,
                                         0.69319f, 0.106052f, 0.0f, 0.0f, 0.0f, 0.015137f, 0.5f };
    std::copy (defaults, defaults + kNumParams, params);
    setSampleRate (48000.0);
}

void Reverb::setSampleRate (double rate)
{
    sr = rate;
    smooth = 1.0 - std::pow (10.0, -200.0 / sr);
    rampSteps = std::max (1, (int) (0.02 * sr + 0.5) - 1);
    fadeSteps = (int) (0.02 * sr + 0.5);
    fadeInSteps = fadeSteps;
    preL.assign (131072, 0.0);
    preR.assign (131072, 0.0);
    lines.clear();
    builtN = 0;
    lines.reserve (128);
    v.reserve (128);
    scratchL.assign (64, 0.0);
    scratchR.assign (64, 0.0);
    {
        const double length = 128 * (double) (float) (12.0 * 16.0) * sr * (double) 0.001f + 0.5;
        int maxTotal = std::max ((int) length, 128);
        while (! isPrime (maxTotal)) ++maxTotal;
        pool.assign ((size_t) maxTotal, 0.0);
    }
    prePos = 0;
    shelfSteps = std::max (1, (int) (sr * 0.023));
    preFadeSteps = 1 - (int) (25.0 * sr * -0.001);
    networkDirty = coefDirty = true;
}

void Reverb::gainTargets (double& dry, double& wet) const
{
    dry = ampOf (params[kDryGain]);
    wet = ampOf (params[kWetGain]);
}

void Reverb::setParameter (int index, float value)
{
    if (index < 0 || index >= kNumParams) return;
    const float old = params[index];
    params[index] = value;
    if (old == value) return;
    if (index == kSeed || index == kQuality || index == kRoomSize)
    {
        if (fading) restartFade = true;
        networkDirty = true;
    }
    coefDirty = true;
}

void Reverb::reset()
{
    for (auto& l : lines)
    {
        std::fill (l.buf, l.buf + l.len, 0.0);
        l.pos = 0;
        l.aps = 0;
        l.low.w1 = l.high.w1 = 0;
    }
    for (ShelfState* s : { &shelfLowL, &shelfLowR, &shelfHighL, &shelfHighR })
        s->v1 = 0;
    std::fill (preL.begin(), preL.end(), 0.0);
    std::fill (preR.begin(), preR.end(), 0.0);
    prePos = 0;
    dryGain = wetGain = crossGain = 0;
    gateL = gateR = 0;
    clock = 0;
    timerNet = timerWet = -1.0;
}

void Reverb::startPreFade()
{
    preNew = preTarget;
    preFadeS = 0;
    preFadeLeft = preFadeSteps;
}

namespace
{
const uint32_t kShelfK = 0x3f800011u;
float fromBits (uint32_t b) { float f; std::memcpy (&f, &b, 4); return f; }
uint32_t toBits (float f) { uint32_t b; std::memcpy (&b, &f, 4); return b; }
}

void Reverb::ShelfRamp::set (const double* c, int n, bool jump)
{
    const float K = fromBits (kShelfK);
    const float r[3] = { (float) c[0], K - (float) c[1], (float) c[2] + K };
    uint32_t t[3];
    for (int k = 0; k < 3; ++k) t[k] = toBits (r[k]);
    if (ready && ! jump && t[0] == target[0] && t[1] == target[1] && t[2] == target[2]) return;
    for (int k = 0; k < 3; ++k) target[k] = t[k];
    if (jump || ! ready)
    {
        for (int k = 0; k < 3; ++k) bits[k] = target[k];
        left = 0;
        ready = true;
        derive();
        return;
    }
    for (int k = 0; k < 3; ++k) step[k] = (int32_t) (((int64_t) target[k] - (int64_t) bits[k]) / n);
    left = n;
}

void Reverb::ShelfRamp::tick()
{
    if (left <= 0) return;
    for (int k = 0; k < 3; ++k) bits[k] = (uint32_t) ((int64_t) bits[k] + step[k]);
    --left;
    derive();
}

void Reverb::ShelfRamp::derive()
{
    const float K = fromBits (kShelfK);
    s0 = fromBits (bits[0]);
    s1 = K - fromBits (bits[1]);
    s2 = fromBits (bits[2]) - K;
}

void Reverb::resume()
{
    if (networkDirty || fading)
    {
        fading = false;
        rebuild();
    }
    if (coefDirty) updateCoefficients();
    std::fill (preL.begin(), preL.end(), 0.0);
    std::fill (preR.begin(), preR.end(), 0.0);
    preFadeLeft = 0;
    timerNet = timerWet = -1.0;
    double dt, wt;
    gainTargets (dt, wt);
    dryGain = dt;
    wetGain = wt * widthA;
    crossGain = wt * widthB;
    preDelay = preTarget;
    for (ShelfRamp* r : { &shelfLow, &shelfHigh })
    {
        for (int k = 0; k < 3; ++k) r->bits[k] = r->target[k];
        r->left = 0;
        r->derive();
    }
    if (params[kHold] < 0.5f)
        for (auto& l : lines)
        {
            std::fill (l.buf, l.buf + l.len, 0.0);
            l.aps = 0;
            l.low.w1 = l.high.w1 = 0;
        }
    started = true;
}

// Network

void Reverb::networkShape (uint32_t& seed, int& n, int& total) const
{
    const float sv = params[kSeed];
    seed = (uint32_t) ((1.0 - (double) sv) * 3966889.0 + (double) sv * 8334647.0);
    const int pairs = 1 + (int) (params[kQuality] * 63.0 + 0.5);
    n = 2 * pairs;
    const float sizeMs = (float) (12.0 * std::pow (16.0, (double) params[kRoomSize]));
    const double length = n * (double) sizeMs * sr * (double) 0.001f + 0.5;
    total = std::max ((int) length, n);
    while (! isPrime (total)) ++total;
}

bool Reverb::networkChanged() const
{
    uint32_t seed; int n, total;
    networkShape (seed, n, total);
    return lines.empty() || seed != builtSeed || n != builtN || total != builtTotal;
}

void Reverb::rebuild()
{
    uint32_t seed; int n, total;
    networkShape (seed, n, total);
    builtSeed = seed; builtN = n; builtTotal = total;

    Twister rng (seed);
    int64_t pos[128];
    for (int i = 0; i < n; ++i)
    {
        int64_t p;
        do p = (int64_t) (((uint64_t) rng.next() * (uint64_t) total) >> 32);
        while (std::find (pos, pos + i, p) != pos + i);
        pos[i] = p;
    }
    int order[128];
    for (int i = 0; i < n; ++i) order[i] = i;
    std::sort (order, order + n, [&] (int a, int b) { return pos[a] < pos[b]; });

    lines.assign (n, Line());
    for (int k = 0; k < n; ++k)
        lines[order[k]].next = order[(k + 1) % n];

    const double g = 4.0 * std::sqrt (total / ((n / 2) * sr));
    size_t offset = 0;
    for (int i = 0; i < n; ++i)
    {
        Line& l = lines[i];
        l.len = (int) (((pos[l.next] - pos[i]) % total + total) % total);
        l.buf = pool.data() + offset;
        offset += (size_t) l.len;
        std::fill (l.buf, l.buf + l.len, 0.0);
        l.side = l.next & 1;
        const int o = l.next, r = o & 1, k = o >> 1;
        l.sign = (r == 0 ? 1.0 : -1.0) * (k % 2 == 0 ? 1.0 : -1.0);
        const double th = ((double) rng.next() / 4294967295.0 - 0.5) * kPi / 8.0;
        const double a = (1 - l.side) * g, b = l.side * g;
        l.tapL = (std::cos (th) * a - std::sin (th) * b) / std::sqrt ((double) n);
        l.tapR = (std::sin (th) * a + std::cos (th) * b) / std::sqrt ((double) n);
    }
    v.assign (n, 0.0);
    networkDirty = false;
    coefDirty = true;
    netIn.value = netOut.value = 0.0;
    holdIn.value = holdIn.target = params[kHold] >= 0.5f ? 0.0 : 1.0;
    holdIn.left = 0;
    netIn.to (1.0, fadeInSteps);
    netOut.to (1.0, fadeInSteps);
}

void Reverb::applySlots (Line& l)
{
    l.low.g = l.slot[0]; l.low.p = l.slot[2]; l.low.z = l.slot[2] - l.slot[1];
    l.high.g = l.slot[3]; l.high.p = l.slot[5]; l.high.z = l.slot[5] - l.slot[4];
}

void Reverb::guardStability (Line& l)
{
    const double gl = l.slot[0], pl = l.slot[2], zl = l.slot[2] - l.slot[1];
    const double gh = l.slot[3], ph = l.slot[5], zh = l.slot[5] - l.slot[4];
    const double dc = std::abs (gl * (1.0 - zl) / (1.0 - pl) * gh * (1.0 - zh) / (1.0 - ph));
    const double ny = std::abs (gl * (1.0 + zl) / (1.0 + pl) * gh * (1.0 + zh) / (1.0 + ph));
    const bool unstable = std::abs (pl) >= 1.0 || std::abs (ph) >= 1.0 || dc > 1.001 || ny > 1.001;
    if (unstable)
        for (int k = 0; k < 6; ++k) l.slot[k] = (float) l.tgt[k];
}

void Reverb::setDamping (Line& l, const double* c)
{
    const double t[6] = { (float) c[0], (double) (float) c[2] + (double) (float) -c[1], (float) c[2],
                          (float) c[3], (double) (float) c[5] + (double) (float) -c[4], (float) c[5] };
    if (! l.ready)
    {
        l.ready = true;
        for (int k = 0; k < 6; ++k) { l.tgt[k] = t[k]; l.slot[k] = (float) t[k]; }
        l.rampLeft = 0;
        applySlots (l);
        return;
    }
    bool same = true;
    for (int k = 0; k < 6; ++k) same = same && t[k] == l.tgt[k];
    if (same) return;
    const float inv = (float) (1.0 / rampSteps);
    for (int k = 0; k < 6; ++k)
    {
        l.tgt[k] = t[k];
        l.step[k] = (float) ((t[k] - l.slot[k]) * inv);
    }
    l.rampLeft = rampSteps;
}

void Reverb::advanceRamps (int m)
{
    for (Ramp* r : { &netIn, &netOut, &holdIn })
        for (int k = 0; k < m && r->left > 0; ++k) r->run();
    for (auto& l : lines)
    {
        if (l.rampLeft <= 0) continue;
        const int k = std::min (m, l.rampLeft);
        for (int j = 0; j < 6; ++j) l.slot[j] = (float) (l.slot[j] + l.step[j] * k);
        l.rampLeft -= k;
        if (l.rampLeft == 0) guardStability (l);
        applySlots (l);
    }
}

void Reverb::updateCoefficients()
{
    const bool newHold = params[kHold] >= 0.5f;
    if (! holdReady) { holdIn.value = holdIn.target = newHold ? 0.0 : 1.0; holdIn.left = 0; holdReady = true; }
    else if (newHold != hold && ! fading) holdIn.to (newHold ? 0.0 : 1.0, fadeSteps);
    hold = newHold;
    const double T = timeOf (params[kTime]);
    const double ml = multOf (params[kLowMult]), mh = multOf (params[kHighMult]);
    const double tl = warp (25.0 * std::pow (40.0, (double) params[kLowXover]), sr);
    const double th = warp (500.0 * std::pow (44.0, (double) params[kHighXover]), sr);
    const double td = warp (10.0 * std::pow (2000.0, (double) params[kDiffusion]), sr);
    apc = (1.0 - td) / (1.0 + td);

    for (auto& l : lines)
    {
        if (fading) break;
        double c[6];
        const double a = hold ? 0.0 : -3.0 * std::log (10.0) * (l.len + 1) / (T * sr);
        const double bl = a / ml, bh = a / mh;
        const double rl = std::exp (bl - a), rh = std::exp (bh - a);
        const double h = std::exp (a / 2.0);
        setSection (c[0], c[1], c[2], tl, rl, shape (a, bl));
        setSection (c[3], c[4], c[5], th, 1.0 / rh, 1.0 / shape (a, bh));
        const double d[6] = { c[0] * h, -c[1] / c[0], -c[2], c[3] * rh * h, -c[4] / c[3], -c[5] };
        const double flat[6] = { 1, 0, 0, 1, 0, 0 };
        setDamping (l, hold ? flat : d);
    }

    const double w = params[kWidth];
    widthA = std::sqrt ((1.0 + w) / 2.0);
    widthB = std::sqrt ((1.0 - w) / 2.0);

    const double lf = 25.0 * std::pow (240.0, (double) params[kLowShelfFreq]);
    const double lg = -18.0 + 24.0 * params[kLowShelfGain];
    const double hf = 250.0 * std::pow (88.0, (double) params[kHighShelfFreq]);
    const double hg = -18.0 + 24.0 * params[kHighShelfGain];
    double lo[3], hi[3];
    setShelf (lo[0], lo[1], lo[2], true, lf, lg, sr);
    setShelf (hi[0], hi[1], hi[2], false, hf, hg, sr);
    const double slo[3] = { lg == 0.0 ? 1.0 : lo[0], lg == 0.0 ? 0.0 : -lo[2], lg == 0.0 ? 0.0 : lo[1] / lo[0] };
    const double shi[3] = { hg == 0.0 ? 1.0 : hi[0], hg == 0.0 ? 0.0 : -hi[2], hg == 0.0 ? 0.0 : hi[1] / hi[0] };
    shelfLow.set (slo, shelfSteps, ! outReady);
    shelfHigh.set (shi, shelfSteps, ! outReady);
    outReady = true;

    gateExponent = 0.5 * params[kGateAmount] * params[kGateAmount];
    gateAttack = 1.0 - std::pow (10.0, -2000.0 / ((10.0 + 1490.0 * params[kGateAttack]) * sr));
    gateRelease = 1.0 - std::pow (10.0, -2000.0 / ((10.0 + 1490.0 * params[kGateRelease]) * sr));
    preDelayExact = 500.0 * params[kPreDelay] * params[kPreDelay] * sr / 1000.0;
    preTarget = (int) preDelayExact;
    if (! preReady) { preDelay = preTarget; preReady = true; }
    else if (preFadeLeft == 0 && preTarget != preDelay) startPreFade();
    cutoffSamples = T * std::max (1.0, std::max (ml, mh)) * sr;
    coefDirty = false;
}

void Reverb::tick (std::vector<Line>& net, std::vector<double>& vv, double xl, double xr, double& oL, double& oR)
{
    const double s = 1.0 / std::sqrt (2.0);
    const int count = (int) net.size();
    oL = oR = 0;
    for (int i = 0; i < count; ++i)
    {
        Line& l = net[i];
        const double y = l.buf[l.pos];
        vv[i] = y;
        oL += l.tapL * y;
        oR += l.tapR * y;
    }
    for (int j = 0; j < count; ++j)
    {
        Line& l = net[j];
        const int o = l.next;
        if (l.rampLeft > 0)
        {
            for (int k = 0; k < 6; ++k) l.slot[k] = (float) (l.slot[k] + l.step[k]);
            if (--l.rampLeft == 0) guardStability (l);
            applySlots (l);
        }
        const double x = (l.side ? xr : xl) + (vv[o] + l.sign * vv[o ^ 1]) * s;
        const double d = l.high.run (l.low.run (x));
        const double y = apc * d + l.aps;
        l.aps = apc * y - d;
        l.buf[l.pos] = y;
        if (++l.pos == l.len) l.pos = 0;
    }
}

void Reverb::processNetwork (const float* inL, const float* inR, int n, double* wl, double* wr)
{
    for (int t = 0; t < n; ++t)
    {
        netIn.run();
        netOut.run();
        holdIn.run();
        const double xl = inL[t] * netIn.value * holdIn.value, xr = inR[t] * netIn.value * holdIn.value;
        double oL, oR;
        tick (lines, v, xl, xr, oL, oR);
        wl[t] = oL * netOut.value;
        wr[t] = oR * netOut.value;
    }
}

void Reverb::process (const float* inL, const float* inR, float* outL, float* outR, int n)
{
    if (networkDirty && ! fading && ! networkChanged()) networkDirty = false;
    const bool holdNow = params[kHold] >= 0.5f;
    if (fading && restartFade)
    {
        netIn.to (0.0, fadeSteps);
        netOut.to (0.0, fadeSteps);
        countdown = fadeSteps;
    }
    restartFade = false;
    if (networkDirty && ! fading)
    {
        if (lines.empty() || ! started) rebuild();
        else if (! holdNow)
        {
            netIn.to (0.0, fadeSteps);
            netOut.to (0.0, fadeSteps);
            countdown = fadeSteps;
            fading = true;
        }
    }
    started = true;
    if (coefDirty) updateCoefficients();
    double dryTarget, wetTarget;
    gainTargets (dryTarget, wetTarget);
    const int preSize = (int) preL.size();

    for (int start = 0; start < n; start += 64)
    {
        const int m = std::min (64, n - start);
        const float* l = inL + start;
        const float* r = inR + start;
        uint32_t bitsOr = 0;
        for (int t = 0; t < m; ++t)
        {
            uint32_t a, b;
            std::memcpy (&a, l + t, 4);
            std::memcpy (&b, r + t, 4);
            bitsOr |= a | b;
        }
        if (! hold)
        {
            timerNet -= m / cutoffSamples;
            timerWet -= m / (cutoffSamples + preDelayExact);
        }
        if ((bitsOr & 0x7fffffffu) >= 0x322bcc77u) timerNet = timerWet = 1.0;
        const bool runWet = timerWet > 0.0;
        const bool runNetwork = runWet && timerNet > 0.0;
        if (runNetwork)
            processNetwork (l, r, m, scratchL.data(), scratchR.data());
        else
            advanceRamps (m), std::fill (scratchL.begin(), scratchL.begin() + m, 0.0), std::fill (scratchR.begin(), scratchR.begin() + m, 0.0);

        for (int t = 0; t < m; ++t)
        {
            double gl = 1, gr = 1;
            if (! runWet) gateL = gateR = 0;
            else
            {
                const double pl = (double) l[t] * l[t], pr = (double) r[t] * r[t];
                gateL += (pl > gateL ? gateAttack : gateRelease) * (pl - gateL);
                gateR += (pr > gateR ? gateAttack : gateRelease) * (pr - gateR);
            }
            if (gateExponent > 0)
            {
                gl = std::pow (std::min (1.0, gateL + 1e-30), gateExponent);
                gr = std::pow (std::min (1.0, gateR + 1e-30), gateExponent);
            }
            double dl = 0, dr = 0;
            if (! runWet)
            {
                if (preFadeLeft > 0)
                {
                    preFadeLeft = 0;
                    preDelay = preNew;
                }
                if (preTarget != preDelay) preDelay = preTarget;
                shelfLow.tick();
                shelfHigh.tick();
            }
            if (runWet)
            {
                preL[prePos] = gl * scratchL[t];
                preR[prePos] = gr * scratchR[t];
                const int mask = preSize - 1;
                dl = preL[(prePos - preDelay) & mask];
                dr = preR[(prePos - preDelay) & mask];
                if (preFadeLeft > 0)
                {
                    const float fs32 = (float) preFadeS;
                    const double gn = std::sqrt (fs32), go = std::sqrt (1.0f - fs32);
                    dl = gn * preL[(prePos - preNew) & mask] + go * dl;
                    dr = gn * preR[(prePos - preNew) & mask] + go * dr;
                    preFadeS = (float) preFadeS + 1.0f / (float) preFadeSteps;
                    if (--preFadeLeft == 0)
                    {
                        preDelay = preNew;
                        if (preTarget != preDelay) startPreFade();
                    }
                }
                prePos = (prePos + 1) & mask;
                shelfLow.tick();
                shelfHigh.tick();
                dl = shelfHighL.run (shelfLowL.run (dl, shelfLow), shelfHigh);
                dr = shelfHighR.run (shelfLowR.run (dr, shelfLow), shelfHigh);
            }
            if (! runWet)
            {
                outL[start + t] = outR[start + t] = 0.0f;
                continue;
            }
            dryGain += smooth * (dryTarget - dryGain);
            wetGain += smooth * (wetTarget * widthA - wetGain);
            crossGain += smooth * (wetTarget * widthB - crossGain);
            outL[start + t] = (float) (dryGain * l[t] + wetGain * dl + crossGain * dr);
            outR[start + t] = (float) (dryGain * r[t] + wetGain * dr + crossGain * dl);
        }
        clock += m;
        if (fading && ! hold)
        {
            countdown -= m;
            if (countdown <= 0) { fading = false; rebuild(); if (coefDirty) updateCoefficients(); }
        }
    }
}

}
