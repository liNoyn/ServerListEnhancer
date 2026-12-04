// 统一内存分配运算符：LeviLamina 要求模组使用 LL 的分配器，否则拒绝加载
#define LL_MEMORY_OPERATORS
#include "ll/api/memory/MemoryOperators.h"

#include "ClientEntry.h"

#include "ClientConfig.h"
#include "ProbeOverlay.h"
#include "ImageProvider.h"
#include "LatencyProbe.h"
#include "JoinService.h"
#include "LoaderVersion.h"
#include "ServerStatus.h"
#include "common/Endpoint.h"
#include "ServerStore.h"

#include "ll/api/Versions.h"
#include "ll/api/event/EventBus.h"
#include "ll/api/event/client/ClientExitLevelEvent.h"
#include "NativeImage.h"
#include "ll/api/event/client/ClientStartJoinLevelEvent.h"
#include "ll/api/io/Logger.h"
#include "ll/api/mod/RegisterHelper.h"

#include <filesystem>

namespace sle::client {

ClientEntry& ClientEntry::getInstance() {
    static ClientEntry instance;
    return instance;
}

ClientEntry::ClientEntry() : mSelf(*ll::mod::NativeMod::current()) {}

bool ClientEntry::load() {
    auto& logger = getSelf().getLogger();
    // LL 不在普通模组依赖集合中；在任何客户端初始化前检查实际运行版本。
    auto const loaderVersion = ll::getLoaderVersion();
    if (!isSupportedLoaderVersion(loaderVersion)) {
        logger.error(
            "ServerListEnhancer (client) には LeviLamina >={} が必要です（現在 {}）。読み込みを中止します",
            kMinimumLoaderVersion,
            loaderVersion.to_string()
        );
        return false;
    }
    logger.info("ServerListEnhancer (client) 読み込み中...");

    // mods/ServerListEnhancer/config/config.json：缺失时写入默认值（调试日志默认关闭）
    auto configPath = getSelf().getConfigDir() / "config.json";
    configPath.make_preferred();
    loadClientConfig(configPath);
    if (debugLogging()) {
        logger.info("デバッグログ有効: {}", configPath.string());
    }

    // mods/ServerListEnhancer/servers.json：自维护的服务器列表
    auto serverPath = getSelf().getConfigDir().parent_path() / "servers.json";
    serverPath.make_preferred();
    auto& store = ServerStore::getInstance();
    store.setPath(serverPath);
    if (store.load()) {
        logger.info("サーバーリストを読み込みました: {} ({} 件)", serverPath.string(), store.list().size());
    } else {
        logger.warn("サーバーリストの読み込みに失敗したか形式が非互換のため、空のリストで起動します: {}", serverPath.string());
    }

    ImageProvider::getInstance().initialize(getSelf().getConfigDir().parent_path() / "cache" / "images");
    ServerStatus::getInstance().setCachePath(getSelf().getConfigDir().parent_path() / "cache" / "discovery.json");
    logger.info("内蔵画像の準備完了（DearOreUI は不要です）");
    logger.info("ServerListEnhancer (client) 読み込み完了");
    return true;
}

bool ClientEntry::enable() {
    startJoinService();
    ImageProvider::getInstance().start();
    LatencyProbe::getInstance().start();
    // Legacy NetherNet status metadata only; image downloads always validate TLS.
    ServerStatus::getInstance().start({.allowSelfSignedNetherNet=true, .allowPlainHttpFallback=true});
    for (auto const& s : ServerStore::getInstance().list())
        ServerStatus::getInstance().request(endpointKey(s.address,s.port),s.address,s.port);
    if (!mJoinListener) {
        mJoinListener = ll::event::EventBus::getInstance().emplaceListener<ll::event::client::ClientStartJoinLevelEvent>(
            [](ll::event::client::ClientStartJoinLevelEvent& event) {
                ClientEntry::getInstance().getSelf().getLogger().info(
                    "サーバーへの接続を開始: name={}, world={}",
                    event.serverName(),
                    event.worldName()
                );
            }
        );
    }
    if (!mExitListener) {
        mExitListener = ll::event::EventBus::getInstance().emplaceListener<ll::event::client::ClientExitLevelEvent>(
            [](ll::event::client::ClientExitLevelEvent&) {
                sle::client::resetAnimatedTextures();
                ClientEntry::getInstance().getSelf().getLogger().info("サーバーから退出しました。現在のセッションは無効です");
            }
        );
    }

    // Use a single native JSON-UI rendering path. The experimental HTML
    // injection is intentionally not started (it targeted an invisible view).

    // P1 探针：验证 AfterUIRenderEvent 叠加可见性与鼠标坐标命中
    registerProbeOverlay();

    getSelf().getLogger().info("ServerListEnhancer (client) 有効化しました");
    return true;
}

bool ClientEntry::disable() {
    stopJoinService();
    if (mJoinListener) {
        ll::event::EventBus::getInstance().removeListener(mJoinListener);
        mJoinListener.reset();
    }
    if (mExitListener) {
        ll::event::EventBus::getInstance().removeListener(mExitListener);
        mExitListener.reset();
    }
    unregisterProbeOverlay();
    ServerStatus::getInstance().stop();
    ImageProvider::getInstance().stop();
    LatencyProbe::getInstance().stop();
    return true;
}

bool ClientEntry::unload() {
    if (!canUnloadJoinService()) {
        getSelf().getLogger().warn("[join] A game callback is still active; restart the client to unload safely");
        return false;
    }
    getSelf().getLogger().info("ServerListEnhancer (client) アンロードしました");
    return true;
}

} // namespace sle::client

LL_REGISTER_MOD(sle::client::ClientEntry, sle::client::ClientEntry::getInstance());
