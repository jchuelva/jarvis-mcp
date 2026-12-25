#pragma once
// Lens colour only; retain the hardware's existing charge/power protections.
// 0 red (normal/charging), 1 orange (<=25%), 2 yellow (<=10%).
// 3-point recovery hysteresis avoids colour flicker around thresholds.
namespace jarvis_battery {
inline int colour(int previous,int percent,bool charging,bool discharging){
    if(charging||!discharging)return 0;
    if(percent<0||percent>100)return previous;
    if(percent<=10 || (previous==2&&percent<13))return 2;
    if(percent<=25 || (previous!=0&&percent<28))return 1;
    return 0;
}
}
