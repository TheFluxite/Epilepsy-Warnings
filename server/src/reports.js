import { authenticate } from "./auth.js";
import { ApiError, json } from "./http.js";

// The mod checks the same limits in src/Constants.hpp
const MIN_REASON_LENGTH = 10;
const MAX_REASON_LENGTH = 300;
const REPORTS_PER_DAY = 10;
const MAX_LEVEL_ID = 2 ** 31 - 1;

function readLevelId(body) {
  const levelId = body.level_id;
  if (!Number.isInteger(levelId) || levelId < 1 || levelId > MAX_LEVEL_ID) throw new ApiError(400, "Invalid level ID");
  return levelId;
}

function readReason(body) {
  const reason = typeof body.reason === "string" ? body.reason.replace(/[\x00-\x1f\x7f]+/g, " ").trim() : "";
  if (reason.length < MIN_REASON_LENGTH) throw new ApiError(400, "Please describe what is seizure-inducing");
  if (reason.length > MAX_REASON_LENGTH) throw new ApiError(400, `The reason can be at most ${MAX_REASON_LENGTH} characters`);
  return reason;
}

async function assertCanReport(env, accountId, levelId) {
  const dayAgo = Math.floor(Date.now() / 1000) - 86400;
  const state = await env.DB.prepare(`SELECT
      EXISTS (SELECT 1 FROM bans WHERE account_id = ?1) AS banned,
      EXISTS (SELECT 1 FROM levels WHERE id = ?2) AS listed,
      (SELECT COUNT(*) FROM reports WHERE account_id = ?1 AND created_at > ?3) AS recent`)
    .bind(accountId, levelId, dayAgo).first();
  if (state.banned) throw new ApiError(403, "You are banned from sending reports");
  if (state.listed) throw new ApiError(409, "This level already has a warning");
  if (state.recent >= REPORTS_PER_DAY) throw new ApiError(429, "You have sent too many reports today");
}

export async function createReport(body, env) {
  const levelId = readLevelId(body);
  const reason = readReason(body);
  const account = await authenticate(body, env);
  await assertCanReport(env, account.id, levelId);

  const { meta } = await env.DB.prepare(
    "INSERT OR IGNORE INTO reports (level_id, account_id, username, reason) VALUES (?, ?, ?, ?)",
  ).bind(levelId, account.id, account.username, reason).run();
  if (!meta.changes) throw new ApiError(409, "You already reported this level");
  return json({ ok: true }, 201);
}
