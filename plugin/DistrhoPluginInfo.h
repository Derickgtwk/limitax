#pragma once
#define DISTRHO_PLUGIN_BRAND   "derick"
#define DISTRHO_PLUGIN_NAME    "Portadora"
#define DISTRHO_PLUGIN_URI     "urn:derick:portadora"
#define DISTRHO_PLUGIN_CLAP_ID "derick.portadora"
#define DISTRHO_PLUGIN_BRAND_ID  Drck
#define DISTRHO_PLUGIN_UNIQUE_ID Prtd
#define DISTRHO_PLUGIN_HAS_UI       1
#define DISTRHO_PLUGIN_IS_RT_SAFE   1
#define DISTRHO_PLUGIN_NUM_INPUTS   2
#define DISTRHO_PLUGIN_NUM_OUTPUTS  2
#define DISTRHO_PLUGIN_WANT_LATENCY 1
#define DISTRHO_UI_USE_NANOVG       1
#define DISTRHO_UI_USER_RESIZABLE   1
#define DISTRHO_UI_DEFAULT_WIDTH    980
#define DISTRHO_UI_DEFAULT_HEIGHT   292
#define DISTRHO_PLUGIN_VST3_CATEGORIES "Fx|Dynamics|Mastering|Stereo"
#define DISTRHO_PLUGIN_CLAP_FEATURES   "audio-effect", "limiter", "mastering", "stereo"
enum { kDrive = 0, kGain, kPeaks, kMode, kOutL, kOutR, kGainPos, kGainNeg, kSat, kSatType, kBite, kIron, kSatMeterL, kSatMeterR, kThreshold, kBypass, kAlgo, kParamCount };
