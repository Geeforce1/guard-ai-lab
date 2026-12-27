#ifndef AI_H
#define AI_H

#ifdef __cplusplus
extern "C" {
#endif

#define AI_GUARD_MAX_HP 100
#define AI_GUARD_COVER_HIT_THRESHOLD 2
#define AI_GUARD_COVER_HP_THRESHOLD 50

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

    float target_x;
    float target_z;

    float cover_x;
    float cover_y;
    float cover_z;

    int hp;
    int max_hp;
    int hits;
    int shots_fired;

    float speed;
    float aim_yaw;

    AIState state;

    /* State-timere */
    float patrol_dir;
    float investigate_timer;
    float alert_timer;
    float flinch_timer;
    float fire_cooldown;

    /* Cover & peek-and-fire cyklus */
    float cover_timer;
    float peek_timer;
    float cover_offset;
    float peek_offset;
    int peek_dir;     /* -1 = venstre, +1 = højre */
    int is_peeking;   /* 0 = gemt bag dækning, 1 = kigger frem/skyder */
} AIGuard;

void ai_guard_init(AIGuard *guard, float x, float z, float cover_x, float cover_z);
void ai_guard_reset(AIGuard *guard);
void ai_guard_damage(AIGuard *guard, int amount);
void ai_guard_set_investigate(AIGuard *guard, float x, float z, float duration);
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
