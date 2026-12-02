#ifndef FACE_BEHAVIOR_H
#define FACE_BEHAVIOR_H

#include "FaceEmotions.hpp"
#include "AsyncTimer.h"
#include "Common.h"

// Manages emotion weighting and random behavior
class FaceBehavior {
public:
    bool RandomBehaviour;

    FaceBehavior() :
        RandomBehaviour(false)
    {}

    // Get a random emotion, weighted. Mood (-100..100) shifts the odds: a good mood makes
    // happy/curious/excited more likely, a bad mood makes grumpy/sad ones more likely.
    FaceEmotions GetRandomEmotion(int8_t mood = 0) {
        // Base odds out of 100 (normal emotions common, extreme ones rare)
        static const uint8_t BASE[EMOTION_COUNT] = {
            /* NORMAL       */ 30,
            /* HAPPY        */ 15,
            /* ANGRY        */ 2,
            /* SAD          */ 5,
            /* SURPRISED    */ 10,
            /* SLEEPY       */ 0,
            /* SCARED       */ 1,
            /* FURIOUS      */ 1,
            /* EXCITED      */ 1,
            /* DISAPPOINTED */ 3,
            /* CONFUSED     */ 5,
            /* CURIOUS      */ 10,
            /* BORED        */ 5,
            /* WORRIED      */ 5,
            /* ANNOYED      */ 3,
            /* SUSPICIOUS   */ 1,
            /* SKEPTICAL    */ 2,
            /* FRUSTRATED   */ 1,
        };

        float m = mood / 100.0f;  // -1..1
        float weights[EMOTION_COUNT];
        float total = 0.0f;
        for (int i = 0; i < EMOTION_COUNT; i++) {
            float w = BASE[i];
            int v = Valence((FaceEmotions)i);
            if (v > 0) {
                w *= 1.0f + 1.5f * m;           // good mood: up to 2.5x, bad mood: down
                if (m > 0 && i == EXCITED) w += 6.0f * m;  // rare normally, common when happy
            } else if (v < 0) {
                w *= 1.0f - 1.5f * m;           // bad mood: up to 2.5x, good mood: down
            }
            if (w < BASE[i] * 0.2f) w = BASE[i] * 0.2f;  // never fully rule anything out
            weights[i] = w;
            total += w;
        }

        float roll = random(0, 10000) / 10000.0f * total;
        for (int i = 0; i < EMOTION_COUNT; i++) {
            roll -= weights[i];
            if (roll < 0.0f && weights[i] > 0.0f) return (FaceEmotions)i;
        }
        return NORMAL;
    }

    // Get random emotion excluding certain ones
    FaceEmotions GetRandomEmotionExcluding(FaceEmotions* exclude, int excludeCount, int8_t mood = 0) {
        FaceEmotions emotion = NORMAL;

        // Try up to 20 times to get a valid emotion
        for (int attempt = 0; attempt < 20; attempt++) {
            emotion = GetRandomEmotion(mood);
            bool valid = true;

            // Check if this emotion is in the exclude list
            for (int i = 0; i < excludeCount; i++) {
                if (emotion == exclude[i]) {
                    valid = false;
                    break;
                }
            }

            if (valid) break;
        }

        return emotion;
    }

    // +1 positive, -1 negative, 0 neutral
    static int Valence(FaceEmotions e) {
        switch (e) {
            case HAPPY: case EXCITED: case CURIOUS:
                return 1;
            case ANGRY: case SAD: case FURIOUS: case DISAPPOINTED: case BORED:
            case WORRIED: case ANNOYED: case SUSPICIOUS: case SKEPTICAL: case FRUSTRATED:
            case SCARED:
                return -1;
            default:
                return 0;
        }
    }
};

#endif // FACE_BEHAVIOR_H
