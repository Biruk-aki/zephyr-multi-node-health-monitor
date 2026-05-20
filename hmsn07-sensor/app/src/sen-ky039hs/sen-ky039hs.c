#include "sen-ky039hs.h"

bool heart_beat_detected(uint32_t raw_val)
{
    static uint32_t max_val;
    static bool is_peak = false;
    bool result = false;

    // Here, the current voltage value at the phototransistor is read and temporarily stored in the rawValue variable.
    raw_val *= (1000 / SAMPLING_DELAY_MS);

    // Should the current value deviate too much from the last maximum value (e.g., because the finger was repositioned or removed), the MaxValue will be reset to establish a new baseline.
    if (raw_val * 4L < max_val)
        max_val = raw_val * 0.8;

    if (raw_val > max_val - (1000 / SAMPLING_DELAY_MS))
    {
        // This is where the actual peak is detected. If a new RawValue is greater than the last maximum value, it is recognized as the peak of the recorded data.
        if (raw_val > max_val)
            max_val = raw_val;
        
        // Only one heartbeat should be assigned to the detected peak.
        if (!is_peak)
            result = true;
        is_peak = true;
    }
    else if (raw_val < max_val - (3000 / SAMPLING_DELAY_MS))
    {
        is_peak = false;

        // The maximum value is slightly reduced with each iteration. This is because otherwise, not only would the value remain constant or decrease with each tap, but also if the finger moved even slightly, the signal would become weaker overall.
        max_val -= (1000 / SAMPLING_DELAY_MS);
    }
    return result;
}