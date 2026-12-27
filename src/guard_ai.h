#ifndef GUARD_AI_H
#define GUARD_AI_H

#include <stdbool.h>

typedef enum {
    AI_PATROL = 0,
    AI_INVESTIGATE,
    AI_ALERT,
    AI_COVER,
    AI_DEAD
} GuardAIState;

typedef struct {
    float x, y, z;
    float vx, vz;
    float yaw;
    float patrol_min_x, patrol_max_x;
    float last_known_x, last_known_z;
    float cover_x, cover_z;
    float state_timer;
    float aim_timer;
    float fire_cooldown;
    float reload_timer;
    float muzzle_flash;
    float hit_flash;
    float fall_angle;
    int hp;
    int max_hp;
    int ammo;
    int mag_size;
    GuardAIState state;
} GuardAI;

typedef struct {
    float x, y, z;
    bool crouching;
    bool alive;
} GuardTargetInfo;

typedef struct {
    float min_x, max_x, min_z, max_z;
} GuardAABB;

const char *guard_ai_state_name(GuardAIState state);
void guard_ai_reset(GuardAI *g, float x, float y, float z, float min_x, float max_x);
void guard_ai_hear_shot(GuardAI *g, float sx, float sz, float radius);
void guard_ai_take_damage(GuardAI *g, int dmg, float hit_x, float hit_z);
void guard_ai_update(GuardAI *g, float dt, float world_time,
                     const GuardTargetInfo *player,
                     const GuardAABB *cover_boxes, int num_cover,
                     bool *out_fired, float *out_damage);

#endif
