#pragma once

#include <cstdint>
#include <vector>

namespace ambience
{

enum Param
{
    kDryGain, kWetGain, kTime, kLowXover, kLowMult, kHighXover, kHighMult, kRoomSize, kQuality, kWidth,
    kPreDelay, kLowShelfFreq, kLowShelfGain, kHighShelfFreq, kHighShelfGain, kSeed, kHold, kGateAmount,
    kGateAttack, kGateRelease, kDiffusion, kNumParams
};

class Reverb
{
public:
    Reverb();

    void setSampleRate (double sr);
    void setParameter (int index, float value);
    float getParameter (int index) const { return params[index]; }
    void reset();
    void resume();
    void process (const float* inL, const float* inR, float* outL, float* outR, int n);

private:
    struct Section
    {
        double b0 = 1, b1 = 0, a1 = 0, x1 = 0, y1 = 0;
        double run (double x)
        {
            const double y = b0 * x + b1 * x1 - a1 * y1;
            x1 = x; y1 = y;
            return y;
        }
    };

    struct Damping
    {
        double g = 1, z = 0, p = 0, w1 = 0;
        double run (double x)
        {
            const double w = g * x + p * w1;
            const double y = w - z * w1;
            w1 = w;
            return y;
        }
    };

    struct Line
    {
        double* buf = nullptr;
        int pos = 0;
        int len = 1;
        int next = 0;
        int side = 0;
        double sign = 1;
        double tapL = 0, tapR = 0;
        double aps = 0;
        Damping low, high;
        double slot[6] = { 1, 0, 0, 1, 0, 0 }, step[6] = {};
        double tgt[6] = {};
        int rampLeft = 0;
        bool ready = false;
    };

    void rebuild();
    void networkShape (uint32_t& seed, int& n, int& total) const;
    bool networkChanged() const;
    void updateCoefficients();
    void setDamping (Line& l, const double* c);
    static void guardStability (Line& l);
    void startPreFade();
    static void applySlots (Line& l);
    void advanceRamps (int m);
    void processNetwork (const float* inL, const float* inR, int n, double* wl, double* wr);
    void tick (std::vector<Line>& net, std::vector<double>& vv, double xl, double xr, double& oL, double& oR);

    double sr = 48000;
    void gainTargets (double& dry, double& wet) const;
    float params[kNumParams];
    bool networkDirty = true, coefDirty = true;

    std::vector<Line> lines;
    std::vector<double> pool;
    std::vector<double> v;
    struct Ramp
    {
        double value = 1, step = 0, target = 1;
        int left = 0;
        void to (double t, int steps) { target = t; step = (t - value) / steps; left = steps; }
        void run () { if (left > 0) { if (--left == 0) value = target; else value += step; } }
    };
    Ramp netIn, netOut, holdIn;
    bool holdReady = false;
    int fadeSteps = 960, fadeInSteps = 960, countdown = 0;
    bool started = false, fading = false, restartFade = false;
    uint32_t builtSeed = 0;
    int builtN = 0, builtTotal = 0;
    double apc = 0;

    double widthA = 1, widthB = 0;
    bool outReady = false;

    struct ShelfRamp
    {
        uint32_t bits[3] = {}, target[3] = {};
        int32_t step[3] = {};
        int left = 0;
        bool ready = false;
        float s0 = 1, s1 = 0, s2 = 0;
        void set (const double* c, int n, bool jump);
        void tick();
        void derive();
    };

    struct ShelfState
    {
        double v1 = 0;
        double run (double x, const ShelfRamp& r)
        {
            const double v = r.s0 * x + r.s1 * v1;
            const double y = v + r.s2 * v1;
            v1 = v;
            return y;
        }
    };

    ShelfRamp shelfLow, shelfHigh;
    ShelfState shelfLowL, shelfLowR, shelfHighL, shelfHighR;
    int shelfSteps = 1104;

    std::vector<double> preL, preR;
    int prePos = 0, preDelay = 0, preTarget = 0, preNew = 0, preFadeLeft = 0, preFadeSteps = 1201;
    double preFadeS = 0;
    bool preReady = false;
    double preDelayExact = 0;

    double dryGain = 0, wetGain = 0, crossGain = 0, smooth = 0;
    double gateL = 0, gateR = 0, gateExponent = 0, gateAttack = 1, gateRelease = 1;
    int rampSteps = 959;

    int64_t clock = 0;
    double timerNet = -1.0, timerWet = -1.0;
    double cutoffSamples = 0;
    bool hold = false;

    std::vector<double> scratchL, scratchR;
};

}
