#!/usr/bin/env python3
"""Overlay JARVIS on the inspected XiaoZhi v2.4.2 source. Fails if anchors changed."""
from pathlib import Path
import shutil
import subprocess
import sys
import re
root=Path(sys.argv[1]).resolve()
here=Path(__file__).resolve().parent
board=root/"main/boards/spotpear/sp-esp32-s3-1.28-box"
def replace(path,old,new):
    s=path.read_text(encoding="utf-8")
    if s.count(old)!=1:
        raise RuntimeError(f"Unexpected base source: {path}, anchor {old!r}")
    path.write_text(s.replace(old,new,1),encoding="utf-8")
# Board-specific tools must fit the XiaoZhi service's observed limit.
custom = re.findall(r'(?m)^    mcp\.AddTool\("([^"]+)"', (here/"jarvis_tools.h").read_text())
common = len(re.findall(r'(?m)^\s+AddTool\("', (root/"main/mcp_server.cc").read_text()))
user_only = len(re.findall(r'(?m)^\s+AddUserOnlyTool\("', (root/"main/mcp_server.cc").read_text()))
assert len(custom) == 18 == len(set(custom)) and len(custom)+common+user_only <= 30, (len(custom),common,user_only)
print("MCP maximum inventory: custom",len(custom),"common",common,"user-only",user_only)
shutil.copyfile(here/"jarvis_tools.h",board/"jarvis_tools.h")
shutil.copyfile(here/"jarvis_football.h",board/"jarvis_football.h")
shutil.copyfile(here/"jarvis_sports.h",board/"jarvis_sports.h")
shutil.copyfile(here/"jarvis_liga_stats.h",board/"jarvis_liga_stats.h")
shutil.copyfile(here/"jarvis_cinema.h",board/"jarvis_cinema.h")
shutil.copyfile(here/"jarvis_streaming.h",board/"jarvis_streaming.h")
shutil.copyfile(here/"jarvis_omdb.h",board/"jarvis_omdb.h")
shutil.copyfile(here/"jarvis_leisure.h",board/"jarvis_leisure.h")
shutil.copyfile(here/"jarvis_health.h",board/"jarvis_health.h")
shutil.copyfile(here/"jarvis_knowledge.h",board/"jarvis_knowledge.h")
shutil.copyfile(here/"jarvis_inventory.h",board/"jarvis_inventory.h")
shutil.copyfile(here/"jarvis_smartlife.h",board/"jarvis_smartlife.h")
shutil.copyfile(here/"jarvis_ilink_protocol.h",board/"jarvis_ilink_protocol.h")
shutil.copyfile(here/"jarvis_ilink.h",board/"jarvis_ilink.h")
import json
board_config=board/"config.json"
cfg=json.loads(board_config.read_text())
assert len(cfg["builds"])==1
cfg["builds"][0]["sdkconfig_append"] += [
 "CONFIG_BT_ENABLED=y", "CONFIG_BT_NIMBLE_ENABLED=y", "CONFIG_BT_BLUEDROID_ENABLED=n",
 "CONFIG_BT_NIMBLE_ROLE_CENTRAL=y", "CONFIG_BT_NIMBLE_ROLE_OBSERVER=y",
 "CONFIG_BT_NIMBLE_ROLE_PERIPHERAL=n", "CONFIG_BT_NIMBLE_ROLE_BROADCASTER=n",
 "CONFIG_BT_NIMBLE_GATT_CLIENT=y", "CONFIG_BT_NIMBLE_GATT_SERVER=n",
 "CONFIG_BT_NIMBLE_SECURITY_ENABLE=n", "CONFIG_BT_NIMBLE_MAX_CONNECTIONS=1",
 "CONFIG_BT_NIMBLE_MEM_ALLOC_MODE_EXTERNAL=y"
]
board_config.write_text(json.dumps(cfg,indent=2))

replace(root/"main/CMakeLists.txt","                    PRIV_REQUIRES\n                        esp_pm","                    PRIV_REQUIRES\n                        esp_http_client\n                        bt\n                        esp_pm")
shutil.copyfile(here/"jarvis_player_stats.h",board/"jarvis_player_stats.h")
shutil.copyfile(here/"jarvis_alarms.h",root/"main/jarvis_alarms.h")
shutil.copyfile(here/"jarvis_voice.h",root/"main/jarvis_voice.h")
shutil.copyfile(here/"jarvis_battery.h",board/"jarvis_battery.h")
subprocess.run([sys.executable,str(here/"make_lens.py"),str(board/"jarvis_lens_generated.h")],check=True)
replace(board/"sp-esp32-s3-1.28-box.cc",'#include "power_manager.h"','#include "power_manager.h"\n#include "jarvis_lens_generated.h"\n#include "jarvis_battery.h"\n#include <cstring>')
replace(board/"sp-esp32-s3-1.28-box.cc",'#include "power_manager.h"','#include "power_manager.h"\n#include "jarvis_tools.h"')
replace(board/"sp-esp32-s3-1.28-box.cc",'        InitializePowerManager();','        InitializePowerManager();\n        jarvis::RegisterTools();')
# Only change the board's visual presentation, not its audio, touch, or power handling.
replace(board/"sp-esp32-s3-1.28-box.cc", """        lv_obj_set_style_pad_right(status_bar_, LV_HOR_RES * 0.33, 0);
    }
};""", """        lv_obj_set_style_pad_right(status_bar_, LV_HOR_RES * 0.33, 0);
        JarvisDarkTheme();
        JarvisRenderLens();
        JarvisApplyVisibility();
    }

    void SetEmotion(const char* emotion) override {
        (void)emotion;
        if (!setup_ui_called_) return;
        DisplayLockGuard lock(this);
        JarvisRenderLens();
        JarvisApplyVisibility();
    }

    void SetStatus(const char* status) override {
        SpiLcdDisplay::SetStatus(status);
        if (!setup_ui_called_ || !status) return;
        DisplayLockGuard lock(this);
        const bool listening = std::strcmp(status, Lang::Strings::LISTENING) == 0;
        const bool connecting = std::strcmp(status, Lang::Strings::CONNECTING) == 0;
        const bool speaking = std::strcmp(status, Lang::Strings::SPEAKING) == 0;
        const bool idle = std::strcmp(status, Lang::Strings::STANDBY) == 0 ||
                          std::strcmp(status, "No molestar") == 0;
        const bool boot = std::strcmp(status, Lang::Strings::INITIALIZING) == 0 ||
                          std::strcmp(status, Lang::Strings::CHECKING_NEW_VERSION) == 0 ||
                          std::strcmp(status, Lang::Strings::LOADING_PROTOCOL) == 0 ||
                          std::strcmp(status, Lang::Strings::REGISTERING_NETWORK) == 0 ||
                          std::strcmp(status, Lang::Strings::DETECTING_MODULE) == 0;
        bool clean = listening || connecting || speaking || idle || boot;
        bool was_clean = lens_only_.exchange(clean);
        if (listening || connecting)
            lens_state_ = 1;
        else if (speaking)
            lens_state_ = 2;
        else
            lens_state_ = 0;
        if (clean && !was_clean && chat_message_label_)
            lv_label_set_text(chat_message_label_, "");
        JarvisRenderLens();
        JarvisApplyVisibility();
    }

    void SetChatMessage(const char* role, const char* content) override {
        // Normal operation: no subtitles or chat bubbles over the optical lens.
        // Provisioning, update and error screens still get their essential text.
        if (!setup_ui_called_ || !lens_only_.load()) {
            SpiLcdDisplay::SetChatMessage(role, content);
            return;
        }
        DisplayLockGuard lock(this);
        JarvisApplyVisibility();
    }

    void SetPreviewImage(std::unique_ptr<LvglImage> image) override {
        if (!lens_only_.load()) SpiLcdDisplay::SetPreviewImage(std::move(image));
    }

    void UpdateStatusBar(bool update_all = false) override {
        // Keep the board's battery/WiFi monitoring, but display only the lens.
        SpiLcdDisplay::UpdateStatusBar(update_all);
        if (!setup_ui_called_) return;
        int level=0;
        bool charging=false, discharging=false;
        const bool valid = Board::GetInstance().GetBatteryLevel(level, charging, discharging);
        DisplayLockGuard lock(this);
        // Skip the initial all-icons tick while the ADC is filling its average.
        if (!update_all && valid) {
            int next = jarvis_battery::colour(battery_colour_, level, charging, discharging);
            if (next != battery_colour_) {
                battery_colour_ = next;
                ESP_LOGI("JARVIS_LENS", "Battery %d%%, colour %d", level, next);
                JarvisRenderLens();
            }
        }
        JarvisApplyVisibility();
    }

    void SetTheme(Theme* theme) override {
        SpiLcdDisplay::SetTheme(theme);
        if (!setup_ui_called_) return;
        DisplayLockGuard lock(this);
        JarvisDarkTheme();
        JarvisRenderLens();
        JarvisApplyVisibility();
    }

private:
    int lens_state_ = 0;
    int rendered_state_ = -1;
    int battery_colour_ = 0;
    std::atomic<bool> lens_only_{true};

    void JarvisApplyVisibility() {
        const bool clean = lens_only_.load();
        // Only reveal essential provisioning/error screens; no routine clock,
        // icons or low-battery text in normal operation.
        for (auto* obj : {top_bar_, status_bar_, bottom_bar_, content_}) {
            if (!obj) continue;
            if (clean) lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
            else if (obj != bottom_bar_) lv_obj_remove_flag(obj, LV_OBJ_FLAG_HIDDEN);
        }
        if (clean) {
            if (emoji_label_) lv_obj_add_flag(emoji_label_, LV_OBJ_FLAG_HIDDEN);
            if (preview_image_) lv_obj_add_flag(preview_image_, LV_OBJ_FLAG_HIDDEN);
            if (emoji_box_) lv_obj_remove_flag(emoji_box_, LV_OBJ_FLAG_HIDDEN);
            if (emoji_image_) lv_obj_remove_flag(emoji_image_, LV_OBJ_FLAG_HIDDEN);
        }
        if (low_battery_popup_) lv_obj_add_flag(low_battery_popup_, LV_OBJ_FLAG_HIDDEN);
    }

    void JarvisDarkTheme() {
        auto dark = lv_color_black();
        auto light = lv_color_white();
        auto screen = lv_screen_active();
        lv_obj_set_style_bg_color(screen, dark, 0);
        if (container_) {
            lv_obj_set_style_bg_image_src(container_, nullptr, 0);
            lv_obj_set_style_bg_color(container_, dark, 0);
        }
        for (auto* bar : {top_bar_, bottom_bar_, content_}) {
            if (bar) lv_obj_set_style_bg_color(bar, dark, 0);
        }
        for (auto* label : {network_label_, status_label_, notification_label_, mute_label_, battery_label_, chat_message_label_}) {
            if (label) lv_obj_set_style_text_color(label, light, 0);
        }
    }
    void JarvisRenderLens() {
        if (!emoji_image_) return;
        if (gif_controller_) {
            gif_controller_->Stop();
            gif_controller_.reset();
        }
        if (emoji_label_) lv_obj_add_flag(emoji_label_, LV_OBJ_FLAG_HIDDEN);
        if (emoji_box_) {
            lv_obj_set_size(emoji_box_, jarvis_lens::size, jarvis_lens::size);
            lv_obj_center(emoji_box_);
        }
        int frame = battery_colour_*3 + lens_state_;
        if (rendered_state_ != frame) {
            lv_image_set_src(emoji_image_, jarvis_lens::image(frame));
            rendered_state_ = frame;
        }
        lv_image_set_scale(emoji_image_, lens_only_.load() ? 256 : 176);
        lv_obj_center(emoji_image_);
        lv_obj_remove_flag(emoji_image_, LV_OBJ_FLAG_HIDDEN);
    }
};""")

# The original periodic status updater called virtual SetStatus("HH:MM"),
# which inadvertently switched our lens-only screen back to the stock bars.
# Remove only this display clock; keep synchronization and DND untouched.
display_core=root/"main/display/lvgl_display/lvgl_display.cc"
replace(display_core, """    // Update time
    if (app.GetDeviceState() == kDeviceStateIdle) {
        if (last_status_update_time_ + std::chrono::seconds(10) <
            std::chrono::system_clock::now()) {
            // Set status to clock "HH:MM"
            time_t now = time(NULL);
            struct tm* tm = localtime(&now);
            // Check if the we have already set the time
            if (tm->tm_year >= 2025 - 1900) {
                char time_str[16];
                strftime(time_str, sizeof(time_str), "%H:%M", tm);
                SetStatus(time_str);
            } else {
                ESP_LOGW(TAG, "System time is not set, tm_year: %d", tm->tm_year);
            }
        }
    }
""", """    // JARVIS lens-only screen: never replace the idle status by a clock.
""")
# Use one-shot low-battery sound rather than a visible popup. Avoid repeat
# sounds if UpdateStatusBar runs every second, and respect quiet hours.
replace(display_core, '#include "application.h"', '#include "application.h"\n#include "jarvis_dnd.h"')
replace(display_core, """        // Check low battery popup only when clock tick event is triggered
        // Because when initializing, the battery level is not ready yet.
        if (low_battery_popup_ != nullptr && !update_all) {
            if (strcmp(icon, MATERIAL_SYMBOLS_BATTERY_ANDROID_0) == 0 && discharging) {
                if (lv_obj_has_flag(low_battery_popup_,
                                    LV_OBJ_FLAG_HIDDEN)) {  // Show if low battery popup is hidden
                    lv_obj_remove_flag(low_battery_popup_, LV_OBJ_FLAG_HIDDEN);
                    app.Schedule([&app]() { app.PlaySound(Lang::Sounds::OGG_LOW_BATTERY); });
                }
            } else {
                // Hide the low battery popup when the battery is not empty
                if (!lv_obj_has_flag(low_battery_popup_,
                                     LV_OBJ_FLAG_HIDDEN)) {  // Hide if low battery popup is shown
                    lv_obj_add_flag(low_battery_popup_, LV_OBJ_FLAG_HIDDEN);
                }
            }
        }""", """        // Lens colour is the visual low-battery indication.
        // Keep the critical audible warning once, outside No molestar.
        if (low_battery_popup_ != nullptr) lv_obj_add_flag(low_battery_popup_, LV_OBJ_FLAG_HIDDEN);
        if (!update_all) {
            static bool notified_empty=false;
            const bool empty = battery_level <= 0 && discharging;
            if (empty && !notified_empty && !jarvis_dnd::active())
                app.Schedule([&app]() { app.PlaySound(Lang::Sounds::OGG_LOW_BATTERY); });
            notified_empty = empty;
        }""")

# No molestar: daily local schedule, independent of cloud dialogue.
shutil.copyfile(here/"jarvis_clock.h",root/"main/jarvis_clock.h")
shutil.copyfile(here/"jarvis_dnd.h",root/"main/jarvis_dnd.h")
ota=root/"main/ota.cc"
replace(ota,'#include "ota.h"','#include "ota.h"\n#include "jarvis_clock.h"')
replace(ota,'            settimeofday(&tv, NULL);','            // The upstream clock is offset to server-provided local time. Keep that\n            // display behavior and remember its offset so JARVIS can recover UTC.\n            jarvis_clock::begin_sync();\n            if (settimeofday(&tv, NULL) == 0) {\n                int offset = cJSON_IsNumber(timezone_offset) ? timezone_offset->valueint : 0;\n                jarvis_clock::finish_sync(offset);\n                ESP_LOGI(TAG, "JARVIS UTC clock synced (server offset %d min)", offset);\n            }')
application=root/"main/application.cc"
replace(application,'#include "application.h"','#include "application.h"\n#include "jarvis_dnd.h"\n#include "jarvis_alarms.h"')
replace(application,'void Application::HandleWakeWordDetectedEvent() {','void Application::HandleWakeWordDetectedEvent() {\n    // Reject a detection that raced the quiet-hours boundary. No popup or cloud call.\n    if (jarvis_dnd::active()) {\n        audio_service_.EnableWakeWordDetection(false);\n        ESP_LOGI(TAG, "JARVIS_DND: ignored wake word during quiet hours");\n        return;\n    }')
replace(application,'            audio_service_.EnableVoiceProcessing(false);\n            audio_service_.EnableWakeWordDetection(true);','            audio_service_.EnableVoiceProcessing(false);\n            audio_service_.EnableWakeWordDetection(!jarvis_dnd::active());')
replace(application,'            display->SetStatus(Lang::Strings::STANDBY);\n            display->ClearChatMessages();','            display->SetStatus(jarvis_dnd::active() ? "No molestar" : Lang::Strings::STANDBY);\n            display->ClearChatMessages();')
# Apply the predicate to both places where AFE wake detection is enabled during conversation.
old='audio_service_.EnableWakeWordDetection(audio_service_.IsAfeWakeWord());'
new='audio_service_.EnableWakeWordDetection(audio_service_.IsAfeWakeWord() && !jarvis_dnd::active());'
source=application.read_text(encoding="utf-8")
if source.count(old)!=2: raise RuntimeError("Unexpected wake word enable sites")
application.write_text(source.replace(old,new),encoding="utf-8")
replace(application,'            display->UpdateStatusBar();\n\n            // Print debug info every 10 seconds','            display->UpdateStatusBar();\n\n            if (jarvis_alarms::tick()) audio_service_.PlaySound(Lang::Sounds::OGG_EXCLAMATION);\n\n            // Existing one-second main task tick: update only on a transition.\n            static bool quiet_initialized = false;\n            static bool quiet_previous = false;\n            bool quiet = jarvis_dnd::active();\n            if (!quiet_initialized || quiet != quiet_previous) {\n                quiet_initialized = true;\n                quiet_previous = quiet;\n                auto state = GetDeviceState();\n                if (quiet) {\n                    audio_service_.EnableWakeWordDetection(false);\n                } else if (state == kDeviceStateIdle) {\n                    audio_service_.EnableWakeWordDetection(true);\n                } else if (state == kDeviceStateListening) {\n                    ConfigureWakeWordForListening();\n                } else if (state == kDeviceStateSpeaking && listening_mode_ != kListeningModeRealtime) {\n                    audio_service_.EnableWakeWordDetection(audio_service_.IsAfeWakeWord());\n                }\n                if (state == kDeviceStateIdle) {\n                    display->SetStatus(quiet ? "No molestar" : Lang::Strings::STANDBY);\n                }\n                ESP_LOGI(TAG, "JARVIS_DND: quiet=%d", quiet);\n            }\n\n            // Print debug info every 10 seconds')
# Keep the visible idle status and any wake re-enable paths consistent at boundaries.
replace(application,'        display->SetStatus(Lang::Strings::STANDBY);\n        display->SetEmotion("neutral");','        display->SetStatus(jarvis_dnd::active() ? "No molestar" : Lang::Strings::STANDBY);\n        display->SetEmotion("neutral");')
source=application.read_text(encoding="utf-8")
old='audio_service_.EnableWakeWordDetection(true);'
if source.count(old)!=3: raise RuntimeError("Unexpected unconditional wake enable sites")
application.write_text(source.replace(old,'audio_service_.EnableWakeWordDetection(!jarvis_dnd::active());'),encoding="utf-8")
service=root/"main/audio/audio_service.cc"
replace(service,'#include "audio_service.h"','#include "audio_service.h"\n#include "application.h"\n#include "jarvis_voice.h"')
replace(service,'        codec_->OutputData(task->pcm);','        static jarvis_voice::Filter jarvis_filter;\n        jarvis_filter.process(task->pcm, codec_->output_sample_rate(), Application::GetInstance().GetDeviceState() == kDeviceStateSpeaking ? jarvis_voice::effective() : 0);\n        codec_->OutputData(task->pcm);')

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
print("JARVIS v0.10 source overlay applied")

# Trace tool selection (names only; never log user arguments or conversations).
mcp_source=root/"main/mcp_server.cc"
replace(mcp_source,'    const int max_payload_size = 8000;', '    if (cursor.empty()) {\n        size_t visible=0;\n        for (auto tool : tools_) { if (!tool->user_only()) ++visible; }\n        ESP_LOGI("JARVIS_MCP", "Inventory visible=%u total=%u", static_cast<unsigned>(visible), static_cast<unsigned>(tools_.size()));\n    }\n    const int max_payload_size = 8000;')
replace(mcp_source,'    auto tool_iter = std::find_if(tools_.begin(), tools_.end(),','    ESP_LOGI("JARVIS_MCP", "Call: %s", tool_name.c_str());\n    auto tool_iter = std::find_if(tools_.begin(), tools_.end(),')
replace(mcp_source,'    if (next_cursor.empty()) {','    ESP_LOGI("JARVIS_MCP", "List page: bytes=%u next=%s", static_cast<unsigned>(json.size()), next_cursor.c_str());\n    if (next_cursor.empty()) {')

# Silent end of conversation: local monotonic inactivity deadline. 
# Existing user speech and pending playback take priority over the timer.
shutil.copyfile(here/"jarvis_idle.h",root/"main/jarvis_idle.h")
shutil.copyfile(here/"jarvis_chime.h",root/"main/jarvis_chime.h")
replace(application,'#include "jarvis_alarms.h"','#include "jarvis_alarms.h"\n#include "jarvis_idle.h"\n#include "jarvis_chime.h"')
replace(application,'        xEventGroupSetBits(event_group_, MAIN_EVENT_VAD_CHANGE);','        if (GetDeviceState() == kDeviceStateListening) jarvis_idle::set_voice(speaking);\n        xEventGroupSetBits(event_group_, MAIN_EVENT_VAD_CHANGE);')
replace(application,'    protocol_->OnAudioChannelOpened([this, codec, &board]() {','    protocol_->OnAudioChannelOpened([this, codec, &board]() {\n        jarvis_idle::closed.store(false);\n        jarvis_idle::speaking.store(false);\n        jarvis_idle::activity.store(0);')
replace(application,'        if (strcmp(type->valuestring, "tts") == 0) {','        if (strcmp(type->valuestring, "tts") == 0) {\n            if (jarvis_idle::closed.load()) return;')
replace(application,'                    aborted_ = false;\n                    SetDeviceState(kDeviceStateSpeaking);','                    if (jarvis_idle::closed.load()) return;\n                    jarvis_idle::speaking.store(false);\n                    aborted_ = false;\n                    SetDeviceState(kDeviceStateSpeaking);')
replace(application,'        } else if (strcmp(type->valuestring, "stt") == 0) {\n            auto text = cJSON_GetObjectItem(root, "text");','        } else if (strcmp(type->valuestring, "stt") == 0) {\n            if (jarvis_idle::closed.load()) return;\n            auto text = cJSON_GetObjectItem(root, "text");\n            if (cJSON_IsString(text) && text->valuestring[0]) jarvis_idle::mark_activity();')
replace(application,'            // Print debug info every 10 seconds','''            static jarvis_idle::Gate silent_end;
            bool waiting = GetDeviceState() == kDeviceStateListening &&
                listening_mode_ != kListeningModeManualStop &&
                !pending_listening_start_ && protocol_ && protocol_->IsAudioChannelOpened() &&
                audio_service_.IsAudioProcessorRunning() && audio_service_.IsPlaybackIdle();
            if (silent_end.tick(jarvis_idle::now_ms(), waiting,
                                jarvis_idle::speaking.load(), jarvis_idle::activity.load()) &&
                !jarvis_idle::speaking.load()) {
                ESP_LOGI("JARVIS_IDLE", "Local silence timeout, close without spoken goodbye");
                jarvis_idle::closed.store(true);
                audio_service_.EnableVoiceProcessing(false);
                protocol_->CloseAudioChannel();
                SetDeviceState(kDeviceStateIdle);
                if (!jarvis_dnd::active()) audio_service_.PlaySound(jarvis_chime::sound());
            }

            // Print debug info every 10 seconds''')

