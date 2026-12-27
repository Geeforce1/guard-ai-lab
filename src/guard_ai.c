#include "guard_ai.h"
#include <math.h>
#include <string.h>

static float clampf(float v, float lo, float hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static float wrap_angle(float a) {
    const float pi = 3.14159265f;
    while (a > pi) a -= 2.0f * pi;
    while (a < -pi) a += 2.0f * pi;
    return a;
}

static bool segment_intersects_aabb_xz(float x0, float z0, float x1, float z1,
                                       const GuardAABB *b) {
    float dx = x1 - x0;
    float dz = z1 - z0;
    float tmin = 0.0f;
    float tmax = 1.0f;

    if (fabsf(dx) < 1e-6f) {
        if (x0 < b->min_x || x0 > b->max_x) return false;
    } else {
        float inv = 1.0f / dx;
        float t1 = (b->min_x - x0) * inv;
        float t2 = (b->max_x - x0) * inv;
        if (t1 > t2) { float tmp = t1; t1 = t2; t2 = tmp; }
        if (t1 > tmin) tmin = t1;
        if (t2 < tmax) tmax = t2;
        if (tmin > tmax) return false;
    }

    if (fabsf(dz) < 1e-6f) {
        if (z0 < b->min_z || z0 > b->max_z) return false;
    } else {
        float inv = 1.0f / dz;
        float t1 = (b->min_z - z0) * inv;
        float t2 = (b->max_z - z0) * inv;
        if (t1 > t2) { float tmp = t1; t1 = t2; t2 = tmp; }
        if (t1 > tmin) tmin = t1;
        if (t2 < tmax) tmax = t2;
        if (tmin > tmax) return false;
    }

    return true;
}

static bool has_line_of_sight(const GuardAI *g, const GuardTargetInfo *player,
                              const GuardAABB *cover, int num_cover) {
    for (int i = 0; i < num_cover; i++) {
        if (segment_intersects_aabb_xz(g->x, g->z, player->x, player->z, &cover[i])) {
            return false;
        }
    }
    return true;
}

static bool in_fov(const GuardAI *g, float tx, float tz, float max_dist, float half_fov_rad) {
    float dx = tx - g->x;
    float dz = tz - g->z;
    float dist = sqrtf(dx * dx + dz * dz);
    if (dist > max_dist) return false;
    if (dist < 0.001f) return true;

    /* Matcher orienteringen fra dit Vita-kamera (-sin(yaw), -cos(yaw)) */
    float fwd_x = -sinf(g->yaw);
    float fwd_z = -cosf(g->yaw);
    float dir_x = dx / dist;
    float dir_z = dz / dist;
    float dot = clampf(fwd_x * dir_x + fwd_z * dir_z, -1.0f, 1.0f);
    return acosf(dot) <= half_fov_rad;
}

static void pick_cover_point(GuardAI *g, const GuardTargetInfo *player,
                             const GuardAABB *cover, int num_cover) {
    float best_score = 1e9f;
    float best_x = g->x;
    float best_z = g->z;

    for (int i = 0; i < num_cover; i++) {
        float cx = 0.5f * (cover[i].min_x + cover[i].max_x);
        float cz = 0.5f * (cover[i].min_z + cover[i].max_z);
        float to_px = player->x - cx;
        float to_pz = player->z - cz;
        float len = sqrtf(to_px * to_px + to_pz * to_pz);
        if (len < 0.001f) continue;

        /* Placer vagten lige bag dækningen set fra spilleren */
        float cand_x = cx - (to_px / len) * 2.2f;
        float cand_z = cz - (to_pz / len) * 2.2f;

        float d_guard = hypotf(cand_x - g->x, cand_z - g->z);
        float d_player = hypotf(cand_x - player->x, cand_z - player->z);
        float score = d_guard * 0.7f - d_player * 0.2f;

        if (score < best_score) {
            best_score = score;
            best_x = cand_x;
            best_z = cand_z;
        }
    }

    g->cover_x = best_x;
    g->cover_z = best_z;
}

static void move_toward(GuardAI *g, float tx, float tz, float speed, float dt) {
    float dx = tx - g->x;
    float dz = tz - g->z;
    float dist = sqrtf(dx * dx + dz * dz);
    if (dist < 0.35f) {
        g->vx = 0.0f;
        g->vz = 0.0f;
        return;
    }

    float nx = dx / dist;
    float nz = dz / dist;
    g->vx = nx * speed;
    g->vz = nz * speed;
    g->x += g->vx * dt;
    g->z += g->vz * dt;

    float desired_yaw = atan2f(-nx, -nz);
    float diff = wrap_angle(desired_yaw - g->yaw);
    g->yaw = wrap_angle(g->yaw + clampf(diff, -5.0f * dt, 5.0f * dt));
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

void guard_ai_reset(GuardAI *g, float x, float y, float z, float min_x, float max_x) {
    memset(g, 0, sizeof(*g));
    g->x = x;
    g->y = y;
    g->z = z;
    g->patrol_min_x = min_x;
    g->patrol_max_x = max_x;
    g->yaw = 1.5708f;
    g->max_hp = 100;
    g->hp = 100;
    g->mag_size = 6;
    g->ammo = 6;
    g->state = AI_PATROL;
}

void guard_ai_hear_shot(GuardAI *g, float sx, float sz, float radius) {
    if (g->state == AI_DEAD) return;
    float dist = hypotf(sx - g->x, sz - g->z);
    if (dist <= radius) {
        g->last_known_x = sx;
        g->last_known_z = sz;
        g->state_timer = 5.0f;
        if (g->state == AI_PATROL) {
            g->state = AI_INVESTIGATE;
        }
    }
}

void guard_ai_take_damage(GuardAI *g, int dmg, float hit_x, float hit_z) {
    if (g->state == AI_DEAD) return;
    g->hp -= dmg;
    g->hit_flash = 0.18f;
    g->last_known_x = hit_x;
    g->last_known_z = hit_z;
    if (g->hp <= 0) {
        g->hp = 0;
        g->state = AI_DEAD;
        g->vx = 0.0f;
        g->vz = 0.0f;
        return;
    }
    if (g->hp <= 50) {
        g->state = AI_COVER;
        g->state_timer = 3.2f;
    } else {
        g->state = AI_ALERT;
        g->state_timer = 6.0f;
    }
}

void guard_ai_update(GuardAI *g, float dt, float world_time,
                     const GuardTargetInfo *player,
                     const GuardAABB *cover_boxes, int num_cover,
                     bool *out_fired, float *out_damage) {
    (void)world_time;
    *out_fired = false;
    *out_damage = 0.0f;

    if (g->hit_flash > 0.0f) g->hit_flash = fmaxf(0.0f, g->hit_flash - dt);
    if (g->muzzle_flash > 0.0f) g->muzzle_flash = fmaxf(0.0f, g->muzzle_flash - dt);
    if (g->fire_cooldown > 0.0f) g->fire_cooldown = fmaxf(0.0f, g->fire_cooldown - dt);

    if (g->state == AI_DEAD) {
        if (g->fall_angle < 1.35f) {
            g->fall_angle = fminf(1.35f, g->fall_angle + dt * 4.5f);
        }
        return;
    }

    if (g->reload_timer > 0.0f) {
        g->reload_timer -= dt;
        if (g->reload_timer <= 0.0f) {
            g->reload_timer = 0.0f;
            g->ammo = g->mag_size;
        }
        return;
    }

    float max_sight = player->crouching ? 26.0f : 38.0f;
    bool sees_player = player->alive &&
                       in_fov(g, player->x, player->z, max_sight, 1.05f) &&
                       has_line_of_sight(g, player, cover_boxes, num_cover);

    if (sees_player) {
        g->last_known_x = player->x;
        g->last_known_z = player->z;
        g->state_timer = 5.5f;
        if (g->state != AI_COVER || g->state_timer < 1.0f) {
            g->state = AI_ALERT;
        }
    } else if (g->state_timer > 0.0f) {
        g->state_timer -= dt;
    }

    switch (g->state) {
        case AI_PATROL: {
            float target_x = (g->vx >= 0.0f) ? g->patrol_max_x : g->patrol_min_x;
            if (fabsf(g->x - target_x) < 0.8f) {
                target_x = (target_x > 0.5f * (g->patrol_min_x + g->patrol_max_x))
                           ? g->patrol_min_x : g->patrol_max_x;
            }
            move_toward(g, target_x, g->z, 2.8f, dt);
            g->aim_timer = 0.0f;
            break;
        }

        case AI_INVESTIGATE: {
            move_toward(g, g->last_known_x, g->last_known_z, 3.6f, dt);
            if (g->state_timer <= 0.0f) {
                g->state = AI_PATROL;
            }
            break;
        }

        case AI_COVER: {
            if (fabsf(g->cover_x - g->x) < 0.1f && fabsf(g->cover_z - g->z) < 0.1f) {
                pick_cover_point(g, player, cover_boxes, num_cover);
            }
            move_toward(g, g->cover_x, g->cover_z, 4.2f, dt);
            if (g->state_timer <= 0.0f) {
                g->state = sees_player ? AI_ALERT : AI_INVESTIGATE;
            }
            break;
        }

        case AI_ALERT: {
            float dx = player->x - g->x;
            float dz = player->z - g->z;
            float dist = sqrtf(dx * dx + dz * dz);
            float desired_yaw = atan2f(-dx, -dz);
            float diff = wrap_angle(desired_yaw - g->yaw);
            g->yaw = wrap_angle(g->yaw + clampf(diff, -7.0f * dt, 7.0f * dt));

            if (sees_player) {
                g->aim_timer += dt;
                if (g->ammo <= 0) {
                    g->reload_timer = 1.6f;
                } else if (g->aim_timer >= 0.45f && g->fire_cooldown <= 0.0f) {
                    *out_fired = true;
                    g->ammo--;
                    g->fire_cooldown = 0.95f;
                    g->muzzle_flash = 0.12f;

                    float base_dmg = (dist < 14.0f) ? 14.0f : 8.0f;
                    if (player->crouching) base_dmg *= 0.7f;
                    *out_damage = base_dmg;
                }
            } else {
                move_toward(g, g->last_known_x, g->last_known_z, 3.8f, dt);
                if (g->state_timer <= 0.0f) {
                    g->state = AI_PATROL;
                }
            }
            break;
        }

        case AI_DEAD:
        default:
            break;
    }
}
