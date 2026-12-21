-- Levels players are warned about
CREATE TABLE levels (
  id INTEGER PRIMARY KEY,
  added_at INTEGER NOT NULL DEFAULT (unixepoch()),
  added_by INTEGER -- reviewer's account ID, NULL for the original GitHub list
);

-- The whole list prebuilt as one row, so serving it costs a single row read
CREATE TABLE snapshot (
  only_row INTEGER PRIMARY KEY CHECK (only_row = 1),
  levels TEXT NOT NULL
);

CREATE TABLE reports (
  id INTEGER PRIMARY KEY AUTOINCREMENT,
  level_id INTEGER NOT NULL,
  account_id INTEGER NOT NULL,
  username TEXT NOT NULL,
  reason TEXT NOT NULL,
  status TEXT NOT NULL DEFAULT 'pending' CHECK (status IN ('pending', 'accepted', 'denied', 'banned')),
  created_at INTEGER NOT NULL DEFAULT (unixepoch()),
  decided_at INTEGER,
  decided_by INTEGER
);
CREATE UNIQUE INDEX one_pending_per_player ON reports (level_id, account_id) WHERE status = 'pending';
CREATE INDEX reports_pending ON reports (id) WHERE status = 'pending';
CREATE INDEX reports_by_account ON reports (account_id, created_at);

CREATE TABLE bans (
  account_id INTEGER PRIMARY KEY,
  username TEXT NOT NULL,
  banned_at INTEGER NOT NULL DEFAULT (unixepoch()),
  banned_by INTEGER NOT NULL
);
