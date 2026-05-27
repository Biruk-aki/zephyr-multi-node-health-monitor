#ifndef MAX30101_H
#define MAX30101_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** Initialize the MAX30101 sensor (must be called before any read). */
int max30101_init(void);

/** Read one raw RED + IR sample from the FIFO. Returns 0 on success. */
int max30101_read(uint32_t *red, uint32_t *ir);

/**
 * Compute a basic SpO2 estimate using the ratio-of-ratios method.
 * Populates *spo2 with a value in [0, 100]. Returns 0 on success.
 */
int max30101_get_spo2(float *spo2);
//configuration command handler
void max30101_apply_config(uint8_t cmd, uint8_t val);

/** Returns 1 if a finger is detected (IR > threshold), 0 otherwise. */
int max30101_finger_detected(void);

#ifdef __cplusplus
}
#endif

#endif /* MAX30101_H */