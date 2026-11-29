#include "DistrhoUI.hpp"

#include "AmbienceGui.hpp"
#include "Banks.hpp"
#include "MouseCursor.hpp"

#include <chrono>
#include <cmath>
#include <cstdlib>
#include <string>

START_NAMESPACE_DISTRHO

class AmbienceUI : public UI, public ambience::GuiHost
{
public:
    AmbienceUI() : UI (ambience::AmbienceGui::kWidth, ambience::AmbienceGui::kHeight), guiOwner (ambience::makeGui (ambience::ambienceBank(), *this)), gui (*guiOwner)
    {
        const ambience::Bank& bank = ambience::ambienceBank();
        for (int k = 0; k < bank.numParams; ++k) values[k] = bank.programs[0].v[k];
        ambience::loadGuiFonts (gfx);
        applyScale (true);
    }

    ~AmbienceUI() override
    {
        if (cursorHidden) cursor.show (getWindow().getNativeWindowHandle());
    }

    float param (int k) const override { return values[k]; }
    void beginEdit (int k) override { editParameter ((uint32_t) k, true); }
    void setParam (int k, float v) override { values[k] = v; setParameterValue ((uint32_t) k, v); }
    void endEdit (int k) override { editParameter ((uint32_t) k, false); }
    void programChanged (int p) override { setState ("program", std::to_string (p).c_str()); }
    void themeChanged (int t) override { setState ("theme", std::to_string (t).c_str()); repaint(); }
    void lockChanged (bool on) override { setState ("lock", on ? "1" : "0"); }
    double sampleRate() const override { return getSampleRate(); }
    void requestSize (int w, int h) override
    {
        const double s = getWidth() / (double) gui.designWidth();
        setSize ((uint) std::lround (w * s), (uint) std::lround (h * s));
    }

    void setCursorHidden (bool hidden) override
    {
        const uintptr_t w = getWindow().getNativeWindowHandle();
        if (hidden && ! cursorHidden)
        {
            cursorHidden = true;
            anchorX = lastX = in.mouseX;
            anchorY = lastY = in.mouseY;
            warping = false;
            cursor.hide (w);
        }
        else if (! hidden && cursorHidden)
        {
            cursorHidden = false;
            cursor.show (w);
            cursor.warp (w, (int) anchorX, (int) anchorY);
            in.mouseX = anchorX;
            in.mouseY = anchorY;
        }
    }

protected:
    void parameterChanged (uint32_t index, float value) override
    {
        if (index < 21) values[index] = value;
        repaint();
    }

    void stateChanged (const char* key, const char* value) override
    {
        const std::string k (key);
        if (k == "program") gui.setProgram (std::atoi (value));
        else if (k == "theme") gui.setTheme (std::atoi (value));
        else if (k == "lock") gui.setLock (std::atoi (value) != 0);
        repaint();
    }

    void uiIdle() override
    {
        if (gui.wantsTimer()) poll();
    }

    void uiScaleFactorChanged (double) override { applyScale (false); repaint(); }

    void onDisplay() override
    {
        gui.draw (gfx, (int) getWidth(), (int) getHeight());
        image.loadFromMemory (reinterpret_cast<const char*> (gfx.pixels()), Size<uint> ((uint) gfx.width(), (uint) gfx.height()),
                              kImageFormatBGRA);
        image.drawAt (getGraphicsContext(), Point<int> (0, 0));
    }

    bool onMouse (const MouseEvent& ev) override
    {
        if (ev.button != 1) return false;
        mods = ev.mod;
        if (! cursorHidden) { in.mouseX = ev.pos.getX(); in.mouseY = ev.pos.getY(); }
        in.left = ev.press;
        poll();
        return true;
    }

    bool onMotion (const MotionEvent& ev) override
    {
        mods = ev.mod;
        if (cursorHidden)
        {
            const double px = ev.pos.getX(), py = ev.pos.getY();
            if (warping)
            {
                if (std::abs (px - anchorX) > 30 || std::abs (py - anchorY) > 30) return true;
                warping = false;
                lastX = anchorX;
                lastY = anchorY;
            }
            const double dx = px - lastX, dy = py - lastY;
            lastX = px;
            lastY = py;
            if (dx == 0 && dy == 0) return true;
            in.mouseX += dx;
            in.mouseY += dy;
            if (std::abs (px - anchorX) > 100 || std::abs (py - anchorY) > 100)
            {
                warping = true;
                cursor.warp (getWindow().getNativeWindowHandle(), (int) anchorX, (int) anchorY);
            }
        }
        else
        {
            in.mouseX = ev.pos.getX();
            in.mouseY = ev.pos.getY();
        }
        poll();
        return true;
    }

    bool onScroll (const ScrollEvent& ev) override
    {
        mods = ev.mod;
        in.wheel = ev.delta.getY();
        poll();
        in.wheel = 0;
        return true;
    }

private:
    void poll()
    {
        in.ctrl = (mods & kModifierControl) != 0;
        in.now = std::chrono::duration<double> (std::chrono::steady_clock::now().time_since_epoch()).count();
        if (gui.update (in)) repaint();
    }

    void applyScale (bool resize)
    {
        const double s = getScaleFactor() > 0 ? getScaleFactor() : 1.0;
        setGeometryConstraints ((uint) std::lround (gui.designWidth() * 0.5 * s),
                                (uint) std::lround (gui.designHeight() * 0.5 * s), true, false);
        if (resize && s != 1.0)
            setSize ((uint) std::lround (gui.designWidth() * s), (uint) std::lround (gui.designHeight() * s));
    }

    std::unique_ptr<ambience::AmbienceGui> guiOwner;
    ambience::AmbienceGui& gui;
    ambience::Gfx gfx;
    OpenGLImage image;
    ambience::MouseCursor cursor;
    float values[21] = {};
    ambience::GuiInput in;
    uint mods = 0;
    bool cursorHidden = false;
    double anchorX = 0, anchorY = 0, lastX = 0, lastY = 0;
    bool warping = false;

    DISTRHO_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AmbienceUI)
};

UI* createUI() { return new AmbienceUI(); }

END_NAMESPACE_DISTRHO
