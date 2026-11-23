#ifndef OFFLINEVOICE_H
#define OFFLINEVOICE_H

#include <Arduino.h>

class OfflineVoice {
public:
    static void init();
    static void startListening();
    static void stopListening();
    static void tick();
    static bool isListening();
    static int  getLastLevel();
    static String getLastCommand();
    static int getSyllableCount();
    static bool hasCommand();
    static void clearCommand();
    static void setThreshold(int level);
};

#endif
