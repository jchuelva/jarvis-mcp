#!/usr/bin/env python3
"""Overlay JARVIS on the inspected XiaoZhi v2.4.2 source. Fails if anchors changed."""
from pathlib import Path
import shutil
import sys
root=Path(sys.argv[1]).resolve()
here=Path(__file__).resolve().parent
board=root/"main/boards/spotpear/sp-esp32-s3-1.28-box"
def replace(path,old,new):
    s=path.read_text(encoding="utf-8")
    if s.count(old)!=1:
        raise RuntimeError(f"Unexpected base source: {path}, anchor {old!r}")
    path.write_text(s.replace(old,new,1),encoding="utf-8")
shutil.copyfile(here/"jarvis_tools.h",board/"jarvis_tools.h")
shutil.copyfile(here/"jarvis_football.h",board/"jarvis_football.h")
replace(board/"sp-esp32-s3-1.28-box.cc",'#include "power_manager.h"','#include "power_manager.h"\n#include "jarvis_tools.h"')
replace(board/"sp-esp32-s3-1.28-box.cc",'        InitializePowerManager();','        InitializePowerManager();\n        jarvis::RegisterTools();')
service=root/"main/audio/audio_service.cc"
replace(service,'                audio_engine_->Feed(std::move(data));','''                // Aggregate signal statistics only; never record or export microphone samples.
                if (bits & AS_EVENT_WAKE_WORD_RUNNING) {
                    static unsigned frames=0; static unsigned peak=0; static unsigned long long sum=0; static unsigned count=0; static unsigned clipped=0;
                    for (int16_t sample:data) {
                        unsigned mag=sample<0?static_cast<unsigned>(-static_cast<int>(sample)):static_cast<unsigned>(sample);
                        if(mag>peak)peak=mag;
                        sum+=mag; ++count; if(mag>=32760)++clipped;
                    }
                    if(++frames>=200) {
                        ESP_LOGI("JARVIS_MIC","wake feed frames=%u peak=%u mean=%u samples=%u clipped=%u",frames,peak,count?static_cast<unsigned>(sum/count):0,count,clipped);
                        frames=0;peak=0;sum=0;count=0;clipped=0;
                    }
                }
                audio_engine_->Feed(std::move(data));''')
engine=root/"main/audio/engines/afe_audio_engine.cc"
replace(engine,'#include "audio_service.h"','#include "audio_service.h"\n#include "settings.h"\n#include <algorithm>')
replace(engine,'            afe_iface_->enable_wakenet(afe_data_);','''            Settings config("jarvis_audio", false);
            int threshold = std::clamp(static_cast<int>(config.GetInt("threshold",52)),45,65);
            int enabled = afe_iface_->enable_wakenet(afe_data_);
            int adjusted = afe_iface_->set_wakenet_threshold ? afe_iface_->set_wakenet_threshold(afe_data_,1,threshold/100.0f) : -1;
            ESP_LOGI("JARVIS_WAKE","WakeNet enable result=%d threshold=%d%% adjustment=%d",enabled,threshold,adjusted);''')
replace(engine,'    if (result->wakeup_state != WAKENET_DETECTED) {','''    static unsigned diagnostic_frames=0;
    if(++diagnostic_frames>=100 || result->wakeup_state==WAKENET_DETECTED) {
        ESP_LOGI("JARVIS_WAKE","AFE frames=%u state=%d model=%d",diagnostic_frames,static_cast<int>(result->wakeup_state),result->wakenet_model_index);
        diagnostic_frames=0;
    }
    if (result->wakeup_state != WAKENET_DETECTED) {''')
codec=root/"main/audio/codecs/es8311_audio_codec.cc"
codec_header=root/"main/audio/codecs/es8311_audio_codec.h"
replace(codec,'#include "es8311_audio_codec.h"','#include "es8311_audio_codec.h"\n#include "settings.h"\n#include <algorithm>')
replace(codec,'    input_gain_ = 30;','''    Settings jarvis_audio("jarvis_audio", false);
    input_gain_ = std::clamp(static_cast<int>(jarvis_audio.GetInt("gain",18)),6,30);
    ESP_LOGI("JARVIS_MIC", "Configured microphone gain %.1f dB", input_gain_);''')
replace(codec_header,'    virtual void SetOutputVolume(int volume) override;','    virtual void SetOutputVolume(int volume) override;\n    virtual void SetInputGain(float gain) override;')
replace(codec,'void Es8311AudioCodec::EnableInput(bool enable) {','''void Es8311AudioCodec::SetInputGain(float gain) {
    std::lock_guard<std::mutex> lock(data_if_mutex_);
    gain = std::clamp(gain, 6.0f, 30.0f);
    if (dev_ != nullptr) {
        int status = esp_codec_dev_set_in_gain(dev_, gain);
        if (status != ESP_OK) {
            ESP_LOGW("JARVIS_MIC", "Microphone gain change failed: %d", status);
            return;
        }
    }
    AudioCodec::SetInputGain(gain);
}

void Es8311AudioCodec::EnableInput(bool enable) {''')
print("JARVIS v0.3 source overlay applied")
