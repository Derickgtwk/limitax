#include "DistrhoPlugin.hpp"
#include "../dsp/Saturator.hpp"
START_NAMESPACE_DISTRHO

class PortadoraPlugin : public Plugin {
public:
    PortadoraPlugin() : Plugin(kParamCount, 0, 0) { prepare(getSampleRate()); }
protected:
    const char* getLabel() const override { return "Portadora"; }
    const char* getDescription() const override { return "Limiter de radio em banda larga, com saturacao."; }
    const char* getMaker() const override { return "derick"; }
    const char* getLicense() const override { return ""; }
    uint32_t getVersion() const override { return d_version(0, 26, 0); }

    void initAudioPort(bool input, uint32_t index, AudioPort& port) override { port.groupId = kPortGroupStereo; Plugin::initAudioPort(input, index, port); }
    void initParameter(uint32_t i, Parameter& p) override {
        p.unit = "dB"; p.ranges.min = 0; p.ranges.def = 0; p.ranges.max = 24;
        switch (i) {
        case kDrive: p.hints = kParameterIsAutomatable; p.name = "Gain"; p.symbol = "drive"; break;
        case kThreshold: p.hints = kParameterIsAutomatable; p.name = "Threshold"; p.symbol = "threshold"; p.ranges.min = -24; p.ranges.max = 0; break;
        case kBypass: p.initDesignation(kParameterDesignationBypass); break;
        case kGain:  p.ranges.max = 30; p.hints = kParameterIsOutput; p.name = "Gain Reduction"; p.symbol = "gr"; break;
        case kPeaks: p.ranges.max = 30; p.hints = kParameterIsOutput; p.name = "Peak Reduction"; p.symbol = "peaks"; break;
        case kOutL: case kOutR:
            p.hints = kParameterIsOutput; p.ranges.min = p.ranges.def = -60; p.ranges.max = 0;
            p.name = i == kOutL ? "Output Left" : "Output Right"; p.symbol = i == kOutL ? "out_l" : "out_r"; break;
        case kSatMeterL: case kSatMeterR: p.hints = kParameterIsOutput; p.name = i == kSatMeterL ? "THD+IMD Left" : "THD+IMD Right"; p.symbol = i == kSatMeterL ? "added_harmonics_l" : "added_harmonics_r"; p.unit = "%"; p.ranges.max = 100; break;
        case kGainPos: p.ranges.max = 30; p.hints = kParameterIsOutput; p.name = "Reduction Positive"; p.symbol = "gr_pos"; break;
        case kGainNeg: p.ranges.max = 30; p.hints = kParameterIsOutput; p.name = "Reduction Negative"; p.symbol = "gr_neg"; break;
        case kSat: p.hints = kParameterIsAutomatable; p.name = "Saturation"; p.symbol = "saturation"; p.unit = "%"; p.ranges.max = 100; break;
        case kBite: p.hints = kParameterIsAutomatable; p.name = "Odd Harmonics"; p.symbol = "bite"; p.unit = "%"; p.ranges.max = 100; break;
        case kSatType: {
            p.hints = kParameterIsAutomatable | kParameterIsInteger; p.name = "Saturation Type"; p.symbol = "saturation_type"; p.unit = "";
            p.ranges.min = 0; p.ranges.def = 1; p.ranges.max = 1;
            ParameterEnumerationValue* const v = new ParameterEnumerationValue[2];
            v[0].label = "Normal"; v[0].value = 0; v[1].label = "Multiband"; v[1].value = 1;
            p.enumValues.count = 2; p.enumValues.restrictedMode = true; p.enumValues.values = v; break; }
        case kIron: {
            p.hints = kParameterIsAutomatable | kParameterIsInteger | kParameterIsBoolean; p.name = "Transformers"; p.symbol = "transformers"; p.unit = "";
            p.ranges.min = 0; p.ranges.def = 0; p.ranges.max = 1; break; }
        case kAlgo: {
            p.hints = kParameterIsAutomatable | kParameterIsInteger; p.name = "Limiter Algorithm"; p.symbol = "algorithm"; p.unit = "";
            p.ranges.min = 0; p.ranges.def = 0; p.ranges.max = 3;
            ParameterEnumerationValue* const v = new ParameterEnumerationValue[4];
            static const char* const names[4] = {"Clinical", "Adaptive", "Radio", "Vintage"};
            for (int k = 0; k < 4; ++k) { v[k].label = names[k]; v[k].value = (float)k; }
            p.enumValues.count = 4; p.enumValues.restrictedMode = true; p.enumValues.values = v; break; }
        case kMode: {
            p.hints = kParameterIsAutomatable | kParameterIsInteger | kParameterIsBoolean; p.name = "Limiter Mode"; p.symbol = "mode"; p.unit = "";
            p.ranges.min = 0; p.ranges.def = 0; p.ranges.max = 1;
            ParameterEnumerationValue* const v = new ParameterEnumerationValue[2];
            v[0].label = "Symmetric"; v[0].value = 0; v[1].label = "Asymmetric"; v[1].value = 1;
            p.enumValues.count = 2; p.enumValues.restrictedMode = true; p.enumValues.values = v; break; }
        }
    }
    float getParameterValue(uint32_t i) const override { return i == kDrive ? drive : i == kThreshold ? thresh : i == kBypass ? bypass : i == kAlgo ? algo : i == kGain ? mGain : i == kPeaks ? mPeaks : i == kMode ? mode : i == kSat ? sat : i == kSatType ? satType : i == kBite ? bite : i == kIron ? iron : i >= kSatMeterL ? mSat[i - kSatMeterL] : i < kGainPos ? mOut[i - kOutL] : mHalf[i - kGainPos]; }
    void setParameterValue(uint32_t i, float v) override { if (i == kDrive) drive = v; else if (i == kThreshold) thresh = v; else if (i == kBypass) bypass = v; else if (i == kAlgo) algo = v; else if (i == kMode) mode = v; else if (i == kSat) sat = v; else if (i == kSatType) satType = v; else if (i == kBite) bite = v; else if (i == kIron) iron = v; }

    void activate() override { prepare(getSampleRate()); }
    void sampleRateChanged(double sr) override { prepare(sr); }

    void run(const float** in, float** out, uint32_t n) override {
        lim.setDrive(drive); lim.setThreshold(thresh); chain.setBypass(bypass > 0.5f); lim.setAlgorithm((int)(algo + 0.5f)); lim.setAsymmetric(mode > 0.5f); chain.setIron(iron > 0.5f, satType > 0.5f);
        chain.sat.setKind((int)(satType + 0.5f)); chain.sat.setBite(bite * 0.01); chain.sat.setAmount(sat * 0.01); chain.process(in, out, (int)n);
        if (bypass > 0.5f) { lim.meterGain = lim.meterPeak = lim.meterSafety = 0; for (int c = 0; c < 2; ++c) lim.meterHalf[c] = chain.meterSat[c] = 0; } // em bypass, so o nivel
        // medidor: sobe na hora e cai 20 dB em 0,5 s, como nos decks da epoca (Sony TC-K8B 0,75 s, Technics RS-M275X 0,5 s, RS-B100 0,32 s)
        const float fall = (float)(40.0 * n / rate);
        mGain  = std::min(30.f, std::max((float)lim.meterGain, std::max(0.f, mGain - fall)));
        mPeaks = std::min(30.f, std::max((float)std::max(lim.meterPeak, lim.meterSafety), std::max(0.f, mPeaks - fall)));
        for (int c = 0; c < 2; ++c) {
            float pk = 1e-3f; for (uint32_t i = 0; i < n; ++i) pk = std::max(pk, std::fabs(out[c][i]));
            mOut[c]  = std::min(0.f, std::max(20.f * std::log10(pk), std::max(-60.f, mOut[c] - fall)));
            mHalf[c] = std::min(30.f, std::max((float)lim.meterHalf[c], std::max(0.f, mHalf[c] - fall)));
            lim.meterHalf[c] = 0;
        }
        for (int c = 0; c < 2; ++c) { mSat[c] = std::min(100.f, std::max((float)chain.meterSat[c], mSat[c] * std::exp(-(float)n / (0.10f * (float)rate)))); chain.meterSat[c] = 0; }
        lim.meterGain = lim.meterPeak = lim.meterSafety = 0;
    }
private:
    void prepare(double sr) { rate = sr; chain.setBypass(bypass > 0.5f); lim.setAlgorithm((int)(algo + 0.5f)); lim.setAsymmetric(mode > 0.5f); chain.setIron(iron > 0.5f, satType > 0.5f); chain.sat.setKind((int)(satType + 0.5f)); chain.sat.setBite(bite * 0.01); chain.sat.setAmount(sat * 0.01); chain.prepare(sr); setLatency((uint32_t)chain.latency()); mGain = mPeaks = mSat[0] = mSat[1] = mHalf[0] = mHalf[1] = 0; mOut[0] = mOut[1] = -60; }
    radiolim::Portadora chain; radiolim::RadioLimiter& lim = chain.lim;
    double rate = 48000;
    float drive = 0, thresh = 0, bypass = 0, algo = 0, mode = 0, sat = 0, satType = 1, bite = 0, iron = 0, mGain = 0, mPeaks = 0, mSat[2] = {0, 0}, mOut[2] = {-60, -60}, mHalf[2] = {0, 0};
    DISTRHO_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PortadoraPlugin)
};
Plugin* createPlugin() { return new PortadoraPlugin(); }
END_NAMESPACE_DISTRHO
