#pragma once

namespace constants {
    // The older Worker name: Cloudflare DNS (1.1.1.1), which Geode often uses, can't resolve the newer one
    inline constexpr auto SERVER_URL = "https://epilepsywarningapi.fluxitegmd.workers.dev";

    // Must match the limits in server/src/index.js
    inline constexpr size_t MIN_REASON_LENGTH = 10;
    inline constexpr size_t MAX_REASON_LENGTH = 300;
}
