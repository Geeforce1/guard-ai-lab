#include "guard_ai.h"
#include <math.h>

void guard_ai_init(GuardAI *g, float x, float z, float cover_x, float cover_z) {
    g->x = x;
    g->z = z;
    g->cover_x = cover_x;
    g->cover_z = cover_z;
    g->hp = 100;
    g->hits = 0;
    g->speed = 95.0f;
    g->state = GUARD_STATE_PATROL;
    g->cover_timer = 2.2f;
    g->peek_timer = 0.0f;
    g->fire_cooldown = 0.4f;
    g->peek_dir = -1;
    g->is_peeking = 0;
}

void guard_ai_apply_damage(GuardAI *g, int dmg) {
    if (g->state == GUARD_STATE_DEAD) return;
    g->hp -= dmg;
    if (g->hp < 0) g->hp = 0;
    g->hits += 1;

    if (g->hp == 0) {
        g->state = GUARD_STATE_DEAD;
        g->is_peeking = 0;
    } else if (g->hits >= 2 || g->hp <= 50) {
        if (g->state != GUARD_STATE_COVER) {
            g->state = GUARD_STATE_COVER;
            g->cover_timer = 2.2f;
            g->peek_timer = 0.0f;
            g->is_peeking = 0;
        }
    } else {
        g->state = GUARD_STATE_ALERT;
    }
}

void guard_ai_update(GuardAI *g, float dt, float player_x, float player_z, int has_los, int *fired_shot) {
    (void)player_x;
    (void)player_z;
    if (fired_shot) *fired_shot = 0;
    if (g->state == GUARD_STATE_DEAD) return;

    if (g->fire_cooldown > 0.0f) {
        g->fire_cooldown -= dt;
        if (g->fire_cooldown < 0.0f) g->fire_cooldown = 0.0f;
    }

    if (g->state == GUARD_STATE_PATROL) {
        if (has_los) {
            g->state = GUARD_STATE_ALERT;
        }
        return;
    }

    if (g->state == GUARD_STATE_ALERT) {
        if (has_los && g->fire_cooldown <= 0.0f) {
            if (fired_shot) *fired_shot = 1;
            g->fire_cooldown = 0.9f;
        }
        return;
    }

    if (g->state == GUARD_STATE_COVER) {
        float dx = g->cover_x - g->x;
        float dz = g->cover_z - g->z;
        float dist = sqrtf(dx * dx + dz * dz);

        if (dist > 6.0f && !g->is_peeking) {
            g->x += (dx / dist) * g->speed * dt;
            g->z += (dz / dist) * g->speed * dt;
            return;
        }

        g->cover_timer -= dt;

        if (!g->is_peeking && g->cover_timer <= 0.0f) {
            g->is_peeking = 1;
            g->peek_timer = 1.25f;
            g->fire_cooldown = 0.2f;
        } else if (g->is_peeking) {
            float target_z = g->cover_z + (float)g->peek_dir * 58.0f;
            float blend = dt * 7.0f;
            if (blend > 1.0f) blend = 1.0f;
            g->z += (target_z - g->z) * blend;

            if (has_los && g->fire_cooldown <= 0.0f) {
                if (fired_shot) *fired_shot = 1;
                g->fire_cooldown = 0.75f;
            }

            g->peek_timer -= dt;
            if (g->peek_timer <= 0.0f) {
                g->is_peeking = 0;
                g->peek_dir *= -1;
                g->cover_timer = 2.6f;
            }
        } else {
            float blend = dt * 6.0f;
            if (blend > 1.0f) blend = 1.0f;
            g->z += (g->cover_z - g->z) * blend;
        }
    }
}
