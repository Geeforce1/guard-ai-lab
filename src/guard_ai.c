#include "guard_ai.h"
#include <math.h>

static float clampf(float v, float lo, float hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static bool segment_intersects_aabb(
    float x1, float z1,
    float x2, float z2,
    const GuardAABB *box
) {
    float t0 = 0.0f;
    float t1 = 1.0f;
    float dx = x2 - x1;
    float dz = z2 - z1;

    float p[4] = { -dx, dx, -dz, dz };
    float q[4] = {
        x1 - box->min_x,
        box->max_x - x1,
        z1 - box->min_z,
        box->max_z - z1
    };

    for (int i = 0; i < 4; i++) {
        if (fabsf(p[i]) < 1e-6f) {
            if (q[i] < 0.0f) return false;
        } else {
            float t = q[i] / p[i];
            if (p[i] < 0.0f) {
                if (t > t1) return false;
                if (t > t0) t0 = t;
            } else {
                if (t < t0) return false;
                if (t < t1) t1 = t;
            }
        }
    }
    return t0 <= t1;
}

static bool has_line_of_sight(
    const GuardAI *guard,
    const GuardTargetInfo *player,
    const GuardAABB *covers,
    int cover_count
) {
    for (int i = 0; i < cover_count; i++) {
        if (segment_intersects_aabb(guard->x, guard->z, player->x, player->z, &covers[i])) {
            return false;
        }
    }
    return true;
}

/* 1. Hjælpefunktion: skubber vagten ud af dækningskasser (AABB) */
static void resolve_aabb_collision(
    GuardAI *guard,
    float radius,
    const GuardAABB *covers,
    int cover_count
) {
    for (int i = 0; i < cover_count; i++) {
        const GuardAABB *b = &covers[i];
        float closest_x = clampf(guard->x, b->min_x, b->max_x);
        float closest_z = clampf(guard->z, b->min_z, b->max_z);
        float dx = guard->x - closest_x;
        float dz = guard->z - closest_z;
        float dist_sq = dx * dx + dz * dz;

        if (dist_sq < radius * radius) {
            float dist = sqrtf(dist_sq);
            if (dist > 1e-5f) {
                float overlap = radius - dist;
                guard->x += (dx / dist) * overlap;
                guard->z += (dz / dist) * overlap;
            } else {
                float left_pen = fabsf(guard->x - b->min_x);
                float right_pen = fabsf(b->max_x - guard->x);
                float top_pen = fabsf(guard->z - b->min_z);
                float bottom_pen = fabsf(b->max_z - guard->z);
                float min_pen = left_pen;
                if (right_pen < min_pen) min_pen = right_pen;
                if (top_pen < min_pen) min_pen = top_pen;
                if (bottom_pen < min_pen) min_pen = bottom_pen;

                if (min_pen == left_pen) guard->x = b->min_x - radius;
                else if (min_pen == right_pen) guard->x = b->max_x + radius;
                else if (min_pen == top_pen) guard->z = b->min_z - radius;
                else guard->z = b->max_z + radius;
            }
        }
    }
}

static void pick_best_cover(
    GuardAI *guard,
    const GuardTargetInfo *player,
    const GuardAABB *covers,
    int cover_count
) {
    if (!covers || cover_count <= 0) {
        guard->has_cover = false;
        guard->cover_x = guard->x;
        guard->cover_z = guard->z;
        return;
    }

    float best_score = 1e9f;
    float best_x = guard->x;
    float best_z = guard->z;

    for (int i = 0; i < cover_count; i++) {
        const GuardAABB *b = &covers[i];
        float cx = 0.5f * (b->min_x + b->max_x);
        float cz = (player->z > 0.5f * (b->min_z + b->max_z))
                     ? (b->min_z - 2.2f)
                     : (b->max_z + 2.2f);

        float dx_g = cx - guard->x;
        float dz_g = cz - guard->z;
        float dist_guard = sqrtf(dx_g * dx_g + dz_g * dz_g);

        float dx_p = cx - player->x;
        float dz_p = cz - player->z;
        float dist_player = sqrtf(dx_p * dx_p + dz_p * dz_p);

        float score = dist_guard - 0.25f * dist_player;
        if (score < best_score) {
            best_score = score;
            best_x = cx;
            best_z = cz;
        }
    }

    guard->has_cover = true;
    guard->cover_x = best_x;
    guard->cover_z = best_z;
}

void guard_ai_reset(
    GuardAI *guard,
    float start_x,
    float start_z,
    float patrol_start_x,
    float patrol_end_x,
    float patrol_z
) {
    guard->x = start_x;
    guard->z = start_z;
    guard->patrol_start_x = patrol_start_x;
    guard->patrol_end_x = patrol_end_x;
    guard->patrol_z = patrol_z;
    guard->patrol_dir = (patrol_end_x >= patrol_start_x) ? 1 : -1;

    guard->target_x = start_x;
    guard->target_z = start_z;

    guard->cover_x = start_x;
    guard->cover_z = start_z;
    guard->has_cover = false;

    guard->max_hp = 100;
    guard->hp = 100;
    guard->hits = 0;
    guard->max_ammo = 30;
    guard->ammo = 30;

    guard->speed = 6.5f;
    guard->fire_cooldown = 0.0f;
    guard->investigate_timer = 0.0f;
    guard->alert_timer = 0.0f;
    guard->flinch_timer = 0.0f;

    guard->cover_timer = 2.0f;
    guard->peek_timer = 0.0f;
    guard->peek_dir = 1;
    guard->is_peeking = false;

    guard->state = AI_PATROL;
}

void guard_ai_hear_shot(GuardAI *guard, float x, float z, float radius) {
    if (!guard || guard->state == AI_DEAD) return;
    float dx = x - guard->x;
    float dz = z - guard->z;
    float dist = sqrtf(dx * dx + dz * dz);
    if (dist <= radius) {
        guard->target_x = x;
        guard->target_z = z;
        guard->investigate_timer = 4.0f;
        if (guard->state == AI_PATROL) {
            guard->state = AI_INVESTIGATE;
        }
    }
}

void guard_ai_take_damage(GuardAI *guard, int amount, float source_x, float source_z) {
    if (!guard || guard->state == AI_DEAD) return;

    guard->hp -= amount;
    if (guard->hp < 0) guard->hp = 0;
    guard->hits += 1;
    guard->flinch_timer = 0.25f;
    guard->target_x = source_x;
    guard->target_z = source_z;

    if (guard->hp == 0) {
        guard->state = AI_DEAD;
        guard->is_peeking = false;
        return;
    }

    if (guard->hits >= 2 && guard->state != AI_COVER) {
        guard->state = AI_COVER;
        guard->cover_timer = 1.8f;
        guard->peek_timer = 0.0f;
        guard->is_peeking = false;
        guard->has_cover = false;
    } else if (guard->state == AI_PATROL || guard->state == AI_INVESTIGATE) {
        guard->state = AI_ALERT;
        guard->alert_timer = 5.0f;
    }
}

void guard_ai_update(
    GuardAI *guard,
    float dt,
    float time_sec,
    const GuardTargetInfo *player,
    const GuardAABB *covers,
    int cover_count,
    bool *fired,
    float *damage_out
) {
    (void)time_sec;
    if (fired) *fired = false;
    if (damage_out) *damage_out = 0.0f;
    if (!guard || guard->state == AI_DEAD) return;

    if (guard->fire_cooldown > 0.0f) {
        guard->fire_cooldown -= dt;
        if (guard->fire_cooldown < 0.0f) guard->fire_cooldown = 0.0f;
    }
    if (guard->flinch_timer > 0.0f) {
        guard->flinch_timer -= dt;
        if (guard->flinch_timer < 0.0f) guard->flinch_timer = 0.0f;
    }

    bool los = (player && player->alive)
                 ? has_line_of_sight(guard, player, covers, cover_count)
                 : false;

    if (guard->state == AI_PATROL) {
        guard->x += (float)guard->patrol_dir * guard->speed * 0.5f * dt;
        if (guard->x > guard->patrol_end_x) {
            guard->x = guard->patrol_end_x;
            guard->patrol_dir = -1;
        } else if (guard->x < guard->patrol_start_x) {
            guard->x = guard->patrol_start_x;
            guard->patrol_dir = 1;
        }
        if (los) {
            guard->state = AI_ALERT;
            guard->alert_timer = 5.0f;
        }
    } else if (guard->state == AI_INVESTIGATE) {
        float dx = guard->target_x - guard->x;
        float dz = guard->target_z - guard->z;
        float dist = sqrtf(dx * dx + dz * dz);
        if (dist > 0.5f) {
            guard->x += (dx / dist) * guard->speed * 0.7f * dt;
            guard->z += (dz / dist) * guard->speed * 0.7f * dt;
        }
        guard->investigate_timer -= dt;
        if (los) {
            guard->state = AI_ALERT;
            guard->alert_timer = 5.0f;
        } else if (guard->investigate_timer <= 0.0f) {
            guard->state = AI_PATROL;
        }
    } else if (guard->state == AI_ALERT) {
        if (los && guard->ammo > 0 && guard->fire_cooldown <= 0.0f) {
            guard->ammo -= 1;
            guard->fire_cooldown = 1.0f;
            if (fired) *fired = true;
            if (damage_out) *damage_out = 12.0f;
        }
        guard->alert_timer -= dt;
        if (!los && guard->alert_timer <= 0.0f) {
            guard->state = AI_INVESTIGATE;
            guard->investigate_timer = 3.0f;
        }
    } else if (guard->state == AI_COVER) {
        if (!guard->has_cover && player) {
            pick_best_cover(guard, player, covers, cover_count);
        }

        float dx = guard->cover_x - guard->x;
        float dz = guard->cover_z - guard->z;
        float dist = sqrtf(dx * dx + dz * dz);

        if (dist > 0.6f && !guard->is_peeking) {
            guard->x += (dx / dist) * guard->speed * dt;
            guard->z += (dz / dist) * guard->speed * dt;
        } else {
            guard->cover_timer -= dt;

            if (!guard->is_peeking && guard->cover_timer <= 0.0f) {
                guard->is_peeking = true;
                guard->peek_timer = 1.25f;
                guard->fire_cooldown = 0.25f;
            } else if (guard->is_peeking) {
                float target_x = clampf(guard->cover_x + (float)guard->peek_dir * 4.5f, -12.0f, 12.0f);
                float blend = clampf(dt * 6.0f, 0.0f, 1.0f);
                guard->x += (target_x - guard->x) * blend;

                if (los && guard->ammo > 0 && guard->fire_cooldown <= 0.0f) {
                    guard->ammo -= 1;
                    guard->fire_cooldown = 0.75f;
                    if (fired) *fired = true;
                    if (damage_out) *damage_out = 15.0f;
                }

                guard->peek_timer -= dt;
                if (guard->peek_timer <= 0.0f) {
                    guard->is_peeking = false;
                    guard->peek_dir *= -1;
                    guard->cover_timer = 2.2f;
                }
            } else {
                float blend = clampf(dt * 5.0f, 0.0f, 1.0f);
                guard->x += (guard->cover_x - guard->x) * blend;
                guard->z += (guard->cover_z - guard->z) * blend;
            }
        }
    }

    /* 2. Kald til sidst i update, så den altid rydder op efter bevægelse */
    resolve_aabb_collision(guard, 0.75f, covers, cover_count);
}

const char *guard_ai_state_name(GuardAIState state) {
    switch (state) {
        case AI_PATROL:      return "PATROL";
        case AI_INVESTIGATE: return "INVESTIGATE";
        case AI_ALERT:       return "ALERT";
        case AI_COVER:       return "COVER";
        case AI_DEAD:        return "DEAD";
        default:             return "UNKNOWN";
    }
}
