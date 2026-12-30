#include "DistrhoPlugin.hpp"
#include "../dsp/RadioLimiter.hpp"
START_NAMESPACE_DISTRHO

class PortadoraPlugin : public Plugin {
public:
    PortadoraPlugin() : Plugin(kParamCount, 0, 0) { prepare(getSampleRate()); }
protected:
    const char* getLabel() const override { return "Portadora"; }
    const char* getDescription() const override { return "Limiter de radio em banda larga, um fader."; }
    const char* getMaker() const override { return "derick"; }
    const char* getLicense() const override { return ""; }
    uint32_t getVersion() const override { return d_version(0, 2, 0); }

    void initAudioPort(bool input, uint32_t index, AudioPort& port) override { port.groupId = kPortGroupStereo; Plugin::initAudioPort(input, index, port); }
    void initParameter(uint32_t i, Parameter& p) override {
        p.unit = "dB"; p.ranges.min = 0; p.ranges.def = 0; p.ranges.max = 24;
        switch (i) {
        case kDrive: p.hints = kParameterIsAutomatable; p.name = "Drive"; p.symbol = "drive"; break;
        case kGain:  p.hints = kParameterIsOutput; p.name = "Gain Reduction"; p.symbol = "gr"; break;
        case kPeaks: p.hints = kParameterIsOutput; p.name = "Peak Reduction"; p.symbol = "peaks"; break;
        case kMode: {
            p.hints = kParameterIsAutomatable | kParameterIsInteger | kParameterIsBoolean; p.name = "Mode"; p.symbol = "mode"; p.unit = "";
            p.ranges.min = 0; p.ranges.def = 0; p.ranges.max = 1;
            ParameterEnumerationValue* const v = new ParameterEnumerationValue[2];
            v[0].label = "Symmetric"; v[0].value = 0; v[1].label = "Asymmetric"; v[1].value = 1;
            p.enumValues.count = 2; p.enumValues.restrictedMode = true; p.enumValues.values = v; break; }
        }
    }
    float getParameterValue(uint32_t i) const override { return i == kDrive ? drive : i == kGain ? mGain : i == kPeaks ? mPeaks : mode; }
    void setParameterValue(uint32_t i, float v) override { if (i == kDrive) drive = v; else if (i == kMode) mode = v; }

    void activate() override { prepare(getSampleRate()); }
    void sampleRateChanged(double sr) override { prepare(sr); }

    void run(const float** in, float** out, uint32_t n) override {
        lim.setDrive(drive); lim.setAsymmetric(mode > 0.5f);
        lim.process(in, out, (int)n);
        // medidor: sobe na hora, cai 20 dB por segundo
        const float fall = (float)(20.0 * n / rate);
        mGain  = std::min(24.f, std::max((float)lim.meterGain, mGain - fall));
        mPeaks = std::min(24.f, std::max((float)std::max(lim.meterClip, lim.meterSafety), mPeaks - fall));
        lim.meterGain = lim.meterClip = lim.meterSafety = 0;
    }
private:
    void prepare(double sr) { rate = sr; lim.setAsymmetric(mode > 0.5f); lim.prepare(sr); setLatency((uint32_t)lim.latency()); mGain = mPeaks = 0; }
    radiolim::RadioLimiter lim;
    double rate = 48000;
    float drive = 0, mode = 0, mGain = 0, mPeaks = 0;
    DISTRHO_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PortadoraPlugin)
};
Plugin* createPlugin() { return new PortadoraPlugin(); }
END_NAMESPACE_DISTRHO
