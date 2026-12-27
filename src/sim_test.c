#include "guard_ai.h"
#include <stdio.h>

int main(void) {
    GuardAABB cover[1] = {
        { .min_x = -2.0f, .max_x = 2.0f, .min_z = 8.0f, .max_z = 10.0f }
    };

    GuardAI guard;
    guard_ai_reset(&guard, -6.0f, 0.0f, 0.0f, -10.0f, 10.0f);

    GuardTargetInfo player = { .x = 0.0f, .y = 2.0f, .z = 22.0f, .crouching = false, .alive = true };

    const float dt = 0.25f;
    for (int step = 0; step < 60; step++) {
        float t = step * dt;

        /* Spilleren skyder et varselsskud ved t = 2.0s */
        if (step == 8) {
            guard_ai_hear_shot(&guard, player.x, player.z, 45.0f);
        }
        /* Spilleren rammer vagten ved t = 8.0s */
        if (step == 32) {
            guard_ai_take_damage(&guard, 60, player.x, player.z);
        }
        /* Sidste skud færdiggør vagten ved t = 12.0s */
        if (step == 48) {
            guard_ai_take_damage(&guard, 60, player.x, player.z);
        }

        bool fired = false;
        float dmg = 0.0f;
        guard_ai_update(&guard, dt, t, &player, cover, 1, &fired, &dmg);

        if (step % 4 == 0 || fired || guard.state == AI_DEAD) {
            printf("t=%5.2fs | state=%-11s | pos=(%5.1f,%5.1f) | hp=%3d | ammo=%d | fired=%s (%.1f)\n",
                   t, guard_ai_state_name(guard.state), guard.x, guard.z,
                   guard.hp, guard.ammo, fired ? "YES" : "no ", dmg);
        }
    }

    return 0;
}
