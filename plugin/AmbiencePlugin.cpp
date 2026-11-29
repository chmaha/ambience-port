#include "DistrhoPlugin.hpp"

#include "ambience.hpp"
#include "Banks.hpp"
#include "ValueText.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

START_NAMESPACE_DISTRHO

namespace
{
const char* const kNames[ambience::kNumParams] = {
    "Dry Gain", "Wet Gain", "Time", "Low X-Over Freq", "Low Time Mult", "High X-Over Freq", "High Time Mult",
    "Room Size", "Quality/Cpu", "Width", "Pre-delay", "Lowshelf Freq", "Lowshelf Cut", "Highshelf Freq",
    "Highshelf Cut", "Seed/Variation", "Hold", "Gating Amount", "Gating Attack Time", "Gating Release Time", "Diffusion" };
}

class AmbiencePlugin : public Plugin
{
public:
    AmbiencePlugin() : Plugin (ambience::kNumParams, 0, 3), bank (ambience::ambienceBank())
    {
        for (int k = 0; k < ambience::kNumParams; ++k) values[k] = bank.programs[0].v[k];
        updateTail();
    }

protected:
    const char* getLabel() const override { return "Ambience"; }
    const char* getDescription() const override { return "Unofficial port of the Smartelectronix Ambience reverb"; }
    const char* getMaker() const override { return DISTRHO_PLUGIN_BRAND; }
    const char* getHomePage() const override { return DISTRHO_PLUGIN_HOMEPAGE; }
    const char* getLicense() const override { return "GPL-3.0-or-later"; }
    uint32_t getVersion() const override { return d_version (1, 0, 0); }

    void initAudioPort (bool input, uint32_t index, AudioPort& port) override
    {
        port.groupId = kPortGroupStereo;
        Plugin::initAudioPort (input, index, port);
    }

    void initParameter (uint32_t index, Parameter& p) override
    {
        p.hints = kParameterIsAutomatable;
        p.name = kNames[index];
        p.symbol = String ("p") + String ((int) index);
        p.ranges.min = 0.0f;
        p.ranges.max = 1.0f;
        p.ranges.def = bank.programs[0].v[index];
    }

    void initState (uint32_t index, State& s) override
    {
        static const char* const keys[3] = { "program", "theme", "lock" };
        s.key = keys[index];
        s.defaultValue = "0";
    }

    float getParameterValue (uint32_t index) const override { return values[index]; }

    void setParameterValue (uint32_t index, float value) override
    {
        values[index] = value;
        reverb.setParameter ((int) index, value);
        if (index == ambience::kTime || index == ambience::kLowMult || index == ambience::kHighMult
            || index == ambience::kPreDelay || index == ambience::kHold)
            updateTail();
    }

    String getParameterValueText (uint32_t index, float value) const override
    {
        return String (ambience::paramText ((int) index, value).c_str());
    }

    String getState (const char* key) const override
    {
        const std::string k (key);
        if (k == "program") return String (program);
        if (k == "theme") return String (theme);
        if (k == "lock") return String (lock);
        return String();
    }

    void setState (const char* key, const char* value) override
    {
        const std::string k (key);
        if (k == "program") program = std::atoi (value);
        else if (k == "theme") theme = std::atoi (value);
        else if (k == "lock") lock = std::atoi (value);
    }

    void activate() override
    {
        reverb.setSampleRate (getSampleRate());
        for (int k = 0; k < ambience::kNumParams; ++k) reverb.setParameter (k, values[k]);
        reverb.resume();
        scratchL.assign (std::max<uint32_t> (getBufferSize(), 4096), 0.0f);
        scratchR.assign (scratchL.size(), 0.0f);
        updateTail();
    }

    void bufferSizeChanged (uint32_t newBufferSize) override
    {
        scratchL.assign (std::max<uint32_t> (newBufferSize, 4096), 0.0f);
        scratchR.assign (scratchL.size(), 0.0f);
    }

    void sampleRateChanged (double) override { updateTail(); }

    void run (const float** inputs, float** outputs, uint32_t frames) override
    {
        uint32_t done = 0;
        while (done < frames)
        {
            const uint32_t n = std::min<uint32_t> (frames - done, (uint32_t) scratchL.size());
            std::copy (inputs[0] + done, inputs[0] + done + n, scratchL.begin());
            std::copy (inputs[1] + done, inputs[1] + done + n, scratchR.begin());
            reverb.process (scratchL.data(), scratchR.data(), outputs[0] + done, outputs[1] + done, (int) n);
            done += n;
        }
    }

private:
    void updateTail()
    {
        if (values[ambience::kHold] >= 0.5f) { setTailLength (kTailInfinite); return; }
        const double t = 0.1 * std::pow (200.0, (double) values[ambience::kTime]);
        const double m = std::max ({ 1.0, 0.1 * std::pow (40.0, (double) values[ambience::kLowMult]),
                                     0.1 * std::pow (40.0, (double) values[ambience::kHighMult]) });
        const double pre = 0.5 * values[ambience::kPreDelay] * values[ambience::kPreDelay];
        const double sr = getSampleRate() > 0 ? getSampleRate() : 48000.0;
        setTailLength ((uint32_t) std::min (4.0e9, (t * m + pre + 0.1) * sr));
    }

    const ambience::Bank& bank;
    ambience::Reverb reverb;
    float values[ambience::kNumParams] = {};
    int program = 0, theme = 0, lock = 0;
    std::vector<float> scratchL, scratchR;

    DISTRHO_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AmbiencePlugin)
};

Plugin* createPlugin() { return new AmbiencePlugin(); }

END_NAMESPACE_DISTRHO
