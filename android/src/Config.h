#pragma once
#include <pl/Config.hpp>
namespace sle::android {
struct Config {
    int version{1};
    bool enabled{true};
    bool autoRefresh{true};
    bool allowPlainHttpFallback{true};
    int udpProbePort{0};
};
}
template<> struct pl::config::Schema<sle::android::Config> {
    static constexpr std::string_view title = "ServerListEnhancer / Android";
    static constexpr std::string_view description = "Mod Menu の server ボタンから独立リストを開きます";
    static constexpr FieldSchema field(std::string_view key) {
        if(key == "version") return {.title="設定バージョン", .readOnly=true};
        if(key == "enabled") return {.title="MOD を有効化"};
        if(key == "autoRefresh") return {.title="起動時にサーバーを自動照会"};
        if(key == "allowPlainHttpFallback") return {.title="NetherNet 平文 HTTP 互換", .description="公開サーバー情報のみに使用。画像の HTTPS 証明書は常に厳密に検証します"};
        if(key == "udpProbePort") return {.title="UDP 探査ポート", .description="0 の場合はサーバーのゲームポートを使用"};
        return {};
    }
};
