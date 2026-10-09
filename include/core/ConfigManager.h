#ifndef CONFIGMANAGER_H
#define CONFIGMANAGER_H

#include <Arduino.h>
#include <ArduinoJson.h>
#include <SD_MMC.h>

class ConfigManager {
public:
    static ConfigManager* getInstance();
    static void destroyInstance();

    template<typename T>
    T get(const char* key) { return doc[key].as<T>(); }

    int getInt(const char* key, int def = 0);
    bool getBool(const char* key, bool def = false);
    float getFloat(const char* key, float def = 0.0f);
    String getString(const char* key, const char* def = "");
    bool has(const char* key);
    int64_t getInt64(const char* key, int64_t def = 0);
    uint64_t getUInt64(const char* key, uint64_t def = 0);

    template<typename T>
    T getOrDefault(const char* key, T def) {
        if (has(key)) return get<T>(key);
        return def;
    }

    void set(const char* key, int64_t val);
    void set(const char* key, bool val);
    void set(const char* key, float val);
    void set(const char* key, const char* val);
    void set(const char* key, String val);

    bool load();
    bool save();
    bool exists(const char* key);
    void remove(const char* key);
    void clear();
    JsonDocument getJSONRedacted();
    bool updateFromJSON(const char* json);
    String exportJSON();
    bool importJSON(const String& json);

    // Default values management
    static const char* DEFAULT_CONFIG_PATH;
    static bool hasDefault(const char* key);
    static int64_t defaultInt(const char* key, int64_t def = 0);
    static bool defaultBool(const char* key, bool def = false);
    static float defaultFloat(const char* key, float def = 0.0f);
    static const char* defaultString(const char* key, const char* def = "");

    // Batch operations
    void saveBatch(const char** keys, int64_t* values, int count);
    bool loadDefaults();

private:
    ConfigManager() {}
    static ConfigManager* instance;
    JsonDocument doc;
};

#endif
