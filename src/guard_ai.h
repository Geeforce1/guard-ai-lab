#ifndef GUARD_AI_H
#define GUARD_AI_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    AI_PATROL = 0,
    AI_INVESTIGATE,
    AI_ALERT,
    AI_COVER,
    AI_DEAD
} GuardAIState;

typedef struct {
    float min_x;
    float max_x;
    float min_z;
    float max_z;
} GuardAABB;

typedef struct {
    float x;
    float y;
    float z;
    bool crouching;
    bool alive;
} GuardTargetInfo;

typedef struct {
    float x;
    float z;
    float patrol_start_x;
    float patrol_end_x;
    float patrol_z;
    int patrol_dir;

    float target_x;
    float target_z;

    float cover_x;
    float cover_z;
    bool has_cover;

    int hp;
    int max_hp;
    int hits;
    int ammo;
    int max_ammo;

    float speed;
    float fire_cooldown;
    float investigate_timer;
    float alert_timer;
    float flinch_timer;

    /* Cover & peek-and-fire cyklus */
    float cover_timer;
    float peek_timer;
    int peek_dir;       /* -1 eller +1 */
    bool is_peeking;

    GuardAIState state;
} GuardAI;

void guard_ai_reset(
    GuardAI *guard,
    float start_x,
    float start_z,
    float patrol_start_x,
    float patrol_end_x,
    float patrol_z
);

void guard_ai_hear_shot(GuardAI *guard, float x, float z, float radius);
void guard_ai_take_damage(GuardAI *guard, int amount, float source_x, float source_z);

void guard_ai_update(
    GuardAI *guard,
    float dt,
    float time_sec,
    const GuardTargetInfo *player,
    const GuardAABB *covers,
    int cover_count,
    bool *fired,
    float *damage_out
);

const char *guard_ai_state_name(GuardAIState state);

#ifdef __cplusplus
}
#endif

#endif /* GUARD_AI_H */
