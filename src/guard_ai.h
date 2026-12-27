#ifndef AI_H
#define AI_H

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    AI_STATE_PATROL = 0,
    AI_STATE_INVESTIGATE,
    AI_STATE_ALERT,
    AI_STATE_COVER,
    AI_STATE_DEAD
} AIState;

typedef struct {
    float x;
    float y;
    float z;

    float cover_x;
    float cover_y;
    float cover_z;

    int hp;
    int max_hp;
    int hits;
    int cover_hit_threshold; /* Standard: 2 hits */

    float speed;
    float aim_yaw;

    AIState state;

    /* Cover & peek-and-fire cyklus */
    float cover_timer;
    float peek_timer;
    float fire_cooldown;
    float flinch_timer;
    int peek_dir;     /* -1 eller +1 */
    int is_peeking;   /* 0 eller 1 */
} AIGuard;

void ai_guard_init(AIGuard *guard, float x, float z, float cover_x, float cover_z);
void ai_guard_reset(AIGuard *guard);
void ai_guard_apply_damage(AIGuard *guard, int damage);
void ai_guard_update(
    AIGuard *guard,
    float dt,
    float player_x,
    float player_z,
    int has_los,
    int *fired_shot
);
const char *ai_guard_state_name(AIState state);

#ifdef __cplusplus
}
#endif

#endif /* AI_H */
