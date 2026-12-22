import { authenticateReviewer, reviewerIds } from "./auth.js";
import { ApiError, json } from "./http.js";
import { forgetCachedList } from "./levels.js";

const PAGE_SIZE = 50;

// Each statement only touches reports that are still pending, so two reviewers can't both decide one
const PENDING = "FROM reports WHERE id = ?1 AND status = 'pending'";

function closeReports(db, where, id, reviewerId, status) {
  return db.prepare(
    `UPDATE reports SET status = ?3, decided_at = unixepoch(), decided_by = ?2 WHERE status = 'pending' AND ${where}`,
  ).bind(id, reviewerId, status);
}

/** The statements that apply each action. The last one tells whether the report was still pending. */
const ACTIONS = {
  accept: (db, id, reviewerId) => [
    db.prepare(`INSERT OR IGNORE INTO levels (id, added_by) SELECT level_id, ?2 ${PENDING}`).bind(id, reviewerId),
    db.prepare("UPDATE snapshot SET levels = (SELECT json_group_array(id) FROM levels)"),
    closeReports(db, `level_id = (SELECT level_id ${PENDING})`, id, reviewerId, "accepted"),
  ],
  deny: (db, id, reviewerId) => [
    closeReports(db, "id = ?1", id, reviewerId, "denied"),
  ],
  ban: (db, id, reviewerId) => [
    db.prepare(`INSERT OR IGNORE INTO bans (account_id, username, banned_by) SELECT account_id, username, ?2 ${PENDING}`)
      .bind(id, reviewerId),
    closeReports(db, `account_id = (SELECT account_id ${PENDING})`, id, reviewerId, "banned"),
  ],
};

export async function countPending(body, env) {
  await authenticateReviewer(body, env);
  const row = await env.DB.prepare("SELECT COUNT(*) AS pending FROM reports WHERE status = 'pending'").first();
  return json({ pending: row.pending });
}

export async function listPending(body, env) {
  await authenticateReviewer(body, env);
  const { results } = await env.DB.prepare(
    "SELECT id, level_id, account_id, username, reason FROM reports WHERE status = 'pending' ORDER BY id LIMIT ?",
  ).bind(PAGE_SIZE).all();
  return json({ reports: results });
}

export async function decide(body, env) {
  const { id, action } = body;
  if (!Number.isInteger(id)) throw new ApiError(400, "Invalid report");
  if (!Object.hasOwn(ACTIONS, action)) throw new ApiError(400, "Invalid action");
  const reviewer = await authenticateReviewer(body, env);

  const target = await env.DB.prepare(`SELECT account_id ${PENDING}`).bind(id).first();
  if (!target) throw new ApiError(409, "This report was already decided");
  if (action === "ban" && reviewerIds(env).includes(target.account_id)) throw new ApiError(400, "Reviewers can't be banned");

  const results = await env.DB.batch(ACTIONS[action](env.DB, id, reviewer.id));
  if (!results.at(-1).meta.changes) throw new ApiError(409, "This report was already decided");
  forgetCachedList();
  return json({ ok: true });
}
