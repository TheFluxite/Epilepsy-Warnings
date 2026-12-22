#pragma once

/// The flagged levels are downloaded at most every 12 hours and checked on the device,
/// so opening a level never needs a request.
namespace levels {
    void refresh();
    bool isFlagged(int levelID);
    void add(int levelID);

    /// Only decides which buttons to show; the server checks every reviewer action itself
    bool isReviewer(int accountID);
}
