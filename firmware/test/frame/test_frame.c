// [AI-GENERATED: Claude Code]
/*
 * test_frame.c - bit-exact check of frame.c (with the real imu_fusion.c) against tools/frame_ref.py.
 * vectors.h (gen_vectors.py) holds sequences of raw samples; for every sample the imu_feed return value and, when
 * true, the three frame_feed outputs are compared. The physical checks (grip roll, facing direction, vertical vs
 * flat circle, frame held during motion) run in gen_vectors.py on the Python twin, which this test ties to the C.
 * Prints "frame tests: all passed (N checks)" and exits 0, or exits 1.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdbool.h>
#include "imu_fusion.h"
#include "frame.h"
#include "vectors.h"

/**
 * Run every sequence and compare with the expected outputs.
 * @return 0 on success, 1 on any mismatch
 */
int main(void)
{
    uint32_t s;
    uint32_t i;
    uint32_t checks = 0u;
    uint32_t fails = 0u;
    for (s = 0u; s < FV_NSEQ; s++) {
        imu_t m;
        frame_t fr;
        imu_init(&m);
        frame_init(&fr);
        for (i = fv_seq[s].start; i < fv_seq[s].start + fv_seq[s].count; i++) {
            const fv_t *v = &fv[i];
            imu_out_t io;
            int16_t out[3] = {0, 0, 0};
            bool r = imu_feed(&m, v->a, v->w, &io);
            checks++;
            if ((r ? 1 : 0) != v->ret) {
                fails++;
                if (fails < 20u) { printf("%s #%lu: imu ret %d, want %d\n", fv_seq[s].name, (unsigned long)i, (int)r, (int)v->ret); }
                continue;
            }
            if (r) {
                frame_feed(&fr, &m, &io, v->a, v->w, out);
                checks++;
                if ((out[0] != v->o[0]) || (out[1] != v->o[1]) || (out[2] != v->o[2])) {
                    fails++;
                    if (fails < 20u) {
                        printf("%s #%lu: got %d %d %d, want %d %d %d\n", fv_seq[s].name, (unsigned long)i,
                               out[0], out[1], out[2], v->o[0], v->o[1], v->o[2]);
                    }
                }
            }
        }
    }
    if (fails != 0u) {
        printf("frame tests: %lu of %lu checks FAILED\n", (unsigned long)fails, (unsigned long)checks);
        return 1;
    }
    printf("frame tests: all passed (%lu checks)\n", (unsigned long)checks);
    return 0;
}
// [END AI-GENERATED]
