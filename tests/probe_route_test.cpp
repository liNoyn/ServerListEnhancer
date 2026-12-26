#include "../src-client/ProbeRoute.h"
#undef NDEBUG
#include <cassert>
#include <iostream>
using sle::client::keepVerifiedProbeUrl;
using Urls = std::vector<std::string>;
int main() {
    // Exact candidate order the game builds for the default port.
    Urls const game{"https://mc.example.com:19132", "https://mc.example.com", "http://mc.example.com:19132", "http://mc.example.com"};
    auto urls = game;
    assert(keepVerifiedProbeUrl(urls, "mc.example.com", 19132, "http") && urls == Urls{"http://mc.example.com:19132"});
    urls = game;
    assert(keepVerifiedProbeUrl(urls, "MC.Example.com", 19132, "https") && urls == Urls{"https://mc.example.com:19132"});
    // Unknown transport, another endpoint or a cached single URL stay untouched.
    urls = game; assert(!keepVerifiedProbeUrl(urls, "mc.example.com", 19132, "") && urls == game);
    urls = game; assert(!keepVerifiedProbeUrl(urls, "other.example.com", 19132, "http") && urls == game);
    urls = game; assert(!keepVerifiedProbeUrl(urls, "mc.example.com", 1913, "http") && urls == game);
    urls = game; assert(!keepVerifiedProbeUrl(urls, "example.com", 19132, "http") && urls == game);
    urls = {"https://mc.example.com:19132"};
    assert(!keepVerifiedProbeUrl(urls, "mc.example.com", 19132, "http") && urls.size() == 1);
    urls.clear(); assert(!keepVerifiedProbeUrl(urls, "mc.example.com", 19132, "http") && urls.empty());
    // Non-default ports only have two candidates; IPv6 is bracketed.
    urls = {"https://127.0.0.1:19140", "http://127.0.0.1:19140"};
    assert(keepVerifiedProbeUrl(urls, "127.0.0.1", 19140, "http") && urls == Urls{"http://127.0.0.1:19140"});
    urls = {"https://[::1]:19140", "http://[::1]:19140"};
    assert(keepVerifiedProbeUrl(urls, "::1", 19140, "http") && urls == Urls{"http://[::1]:19140"});
    std::cout << "verified transport narrows game probe candidates, unknown endpoints untouched: PASS\n";
}
