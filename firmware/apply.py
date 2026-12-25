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
replace(board/"sp-esp32-s3-1.28-box.cc",'#include "power_manager.h"','#include "power_manager.h"\n#include "jarvis_tools.h"')
replace(board/"sp-esp32-s3-1.28-box.cc",'        InitializePowerManager();','        InitializePowerManager();\n        jarvis::RegisterTools();')
service=root/"main/audio/audio_service.cc"
replace(service,'                audio_engine_->Feed(std::move(data));','''                // Aggregate signal statistics only; never record or export microphone samples.
                if (bits & AS_EVENT_WAKE_WORD_RUNNING) {
                    static unsigned frames=0; static unsigned peak=0; static unsigned long long sum=0; static unsigned count=0;
                    for (int16_t sample:data) {
                        unsigned mag=sample<0?static_cast<unsigned>(-static_cast<int>(sample)):static_cast<unsigned>(sample);
                        if(mag>peak)peak=mag;
                        sum+=mag; ++count;
                    }
                    if(++frames>=200) {
                        ESP_LOGI("JARVIS_MIC","wake feed frames=%u peak=%u mean=%u samples=%u",frames,peak,count?static_cast<unsigned>(sum/count):0,count);
                        frames=0;peak=0;sum=0;count=0;
                    }
                }
                audio_engine_->Feed(std::move(data));''')
engine=root/"main/audio/engines/afe_audio_engine.cc"
replace(engine,'            afe_iface_->enable_wakenet(afe_data_);','''            afe_iface_->enable_wakenet(afe_data_);
            ESP_LOGI("JARVIS_WAKE","WakeNet enable requested");''')
replace(engine,'    if (result->wakeup_state != WAKENET_DETECTED) {','''    static unsigned diagnostic_frames=0;
    if(++diagnostic_frames>=100 || result->wakeup_state==WAKENET_DETECTED) {
        ESP_LOGI("JARVIS_WAKE","AFE frames=%u state=%d model=%d",diagnostic_frames,static_cast<int>(result->wakeup_state),result->wakenet_model_index);
        diagnostic_frames=0;
    }
    if (result->wakeup_state != WAKENET_DETECTED) {''')
print("JARVIS v0.1 source overlay applied")
