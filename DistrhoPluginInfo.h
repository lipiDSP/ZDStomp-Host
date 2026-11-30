#ifndef DISTRHO_PLUGIN_INFO_H_INCLUDED
#define DISTRHO_PLUGIN_INFO_H_INCLUDED

#define DISTRHO_PLUGIN_BRAND           "Zoom Emulator Project"
#define DISTRHO_PLUGIN_NAME            "ZD Stomp Host"
#define DISTRHO_PLUGIN_URI             "https://github.com/user/ZDStompHost"
#define DISTRHO_PLUGIN_CLAP_ID         "com.zoomemulatorproject.zdstomphost"
#define DISTRHO_PLUGIN_BRAND_ID        ZmEp
#define DISTRHO_PLUGIN_UNIQUE_ID       ZMSR
#define DPF_VST3_DONT_USE_BRAND_ID

#define DISTRHO_PLUGIN_HAS_UI          1
#define DISTRHO_PLUGIN_IS_RT_SAFE      1
#define DISTRHO_PLUGIN_NUM_INPUTS      2
#define DISTRHO_PLUGIN_NUM_OUTPUTS     2
#define DISTRHO_PLUGIN_WANT_MIDI_INPUT 1
#define DISTRHO_PLUGIN_WANT_MIDI_AS_MPE 1

#define DISTRHO_PLUGIN_WANT_STATE      1
#define DISTRHO_PLUGIN_WANT_FULL_STATE 1
#define DISTRHO_PLUGIN_WANT_TIMEPOS    1

#define DISTRHO_UI_USE_NANOVG          1
#define DISTRHO_UI_FILE_BROWSER        1
#define DISTRHO_UI_DEFAULT_WIDTH       960
#define DISTRHO_UI_DEFAULT_HEIGHT      520

#endif