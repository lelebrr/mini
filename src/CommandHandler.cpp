#include "CommandHandler.h"
#include "core/ConfigManager.h"

static void (*cmd_callback)(const char*) = nullptr;

void CommandHandler::init() {
    cmd_callback = nullptr;
    Serial.println("[CommandHandler] Inicializado");
}

void CommandHandler::handle(const char* cmd) {
    if (!cmd || !cmd[0]) return;
    Serial.printf("[CommandHandler] Comando: %s\n", cmd);
    if (cmd_callback) cmd_callback(cmd);
}

void CommandHandler::handleJSON(const char* json) {
    if (!json || !json[0]) return;
    bool ok = ConfigManager::getInstance()->updateFromJSON(json);
    Serial.printf("[CommandHandler] JSON update: %s\n", ok ? "OK" : "ERRO");
}

void CommandHandler::setCallback(void (*cb)(const char*)) {
    cmd_callback = cb;
}
