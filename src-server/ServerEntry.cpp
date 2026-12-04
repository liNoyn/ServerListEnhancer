// 统一内存分配运算符：LeviLamina 要求模组使用 LL 的分配器，否则拒绝加载
#define LL_MEMORY_OPERATORS
#include "ll/api/memory/MemoryOperators.h"

#include "ServerEntry.h"

#include "ServerConfig.h"
#include "JoinInfoExtension.h"
#include "UdpEcho.h"

#include "ll/api/command/Command.h"
#include "ll/api/command/CommandHandle.h"
#include "ll/api/command/CommandRegistrar.h"
#include "ll/api/io/Logger.h"
#include "ll/api/mod/RegisterHelper.h"
#include "mc/server/commands/CommandOrigin.h"
#include "mc/server/commands/CommandOutput.h"
#include "mc/server/commands/CommandPermissionLevel.h"

#include <filesystem>
#include <string>

namespace sle::server {

// Reflection of required parameter names needs externally linked types (Boost.PFR).
enum class AdminAction { reload };
struct ActionParam {
    AdminAction action;
};

namespace {
constexpr char kCommandName[] = "sle";

void registerCommand() {
    auto& registrar = ll::command::CommandRegistrar::getInstance(false);
    registrar.tryRegisterEnum<AdminAction>();

    auto& command = registrar.getOrCreateCommand(kCommandName, "ServerListEnhancer 管理コマンド", CommandPermissionLevel::GameDirectors);

    command.overload<ActionParam>().required("action").execute(
        [](CommandOrigin const&, CommandOutput& output, ActionParam const& param, Command const&) {
            switch (param.action) {
            case AdminAction::reload:
                if (ConfigManager::getInstance().reload()) {
                    startUdpEcho(ConfigManager::getInstance().get().udpProbePort);
                    refreshJoinInfoSnapshot();
                    output.success("設定を再読み込みしました。/v1/join スナップショットを公開しました");
                } else {
                    output.error("設定の再読み込みに失敗しました。config.json を確認してください");
                }
                break;
            }
        }
    );
}

} // namespace

ServerEntry& ServerEntry::getInstance() {
    static ServerEntry instance;
    return instance;
}

ServerEntry::ServerEntry() : mSelf(*ll::mod::NativeMod::current()) {}

bool ServerEntry::load() {
    auto& logger = getSelf().getLogger();
    logger.info("ServerListEnhancer (server) 読み込み中...");

    auto configDir = getSelf().getConfigDir();
    std::error_code ec;
    std::filesystem::create_directories(configDir, ec);
    if (ec) {
        logger.error("設定ディレクトリの作成に失敗: {}", ec.message());
        return false;
    }
    auto configPath = configDir / "config.json";
    configPath.make_preferred();

    if (!ConfigManager::getInstance().load(configPath)) {
        logger.error("設定の読み込みに失敗: {}", configPath.string());
        return false;
    }
    auto const& cfg = ConfigManager::getInstance().get();
    logger.setLevel(static_cast<ll::io::LogLevel>(cfg.logLevel));
    logger.info("設定を読み込みました: {}", configPath.string());
    refreshJoinInfoSnapshot();
    return true;
}

bool ServerEntry::enable() {
    if (!installJoinInfoExtension()) return false;
    if(!startUdpEcho(ConfigManager::getInstance().get().udpProbePort))getSelf().getLogger().warn("UDP 探査ポートが無効です。設定またはポートの使用状況を確認してください");
    setJoinInfoEnabled(true);
    registerCommand();
    getSelf().getLogger().info("ServerListEnhancer (server) 有効化しました");
    return true;
}

bool ServerEntry::disable() {
    stopUdpEcho();
    uninstallJoinInfoExtension();
    return true;
}

bool ServerEntry::unload() {
    getSelf().getLogger().warn("HTTP コールバックはゲームが保持しています。ホットアンロード非対応のため、MOD 更新時はサーバーを再起動してください。");
    return false;
}

} // namespace sle::server

LL_REGISTER_MOD(sle::server::ServerEntry, sle::server::ServerEntry::getInstance());
