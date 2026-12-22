const MAX_REASON = 300;
const MIN_REASON = 10;
const REPORTS_PER_DAY = 10;
const MAX_BODY = 8192;
const LIST_MEMORY_MS = 60_000;

let listCache = null;

class ApiError extends Error {
  constructor(status, message) {
    super(message);
    this.status = status;
  }
}

const json = (data, status = 200, headers = {}) => Response.json(data, { status, headers });
const reviewers = (env) => env.REVIEWERS.split(",").map(Number).filter(Boolean);

export default {
  async fetch(request, env) {
    const route = `${request.method} ${new URL(request.url).pathname}`;
    // Old mod versions (before v2.0.0) asked /id/<level> for every level. Answer without touching the database.
    if (route.startsWith("GET /id/")) {
      return json({ error: "This API was shut down. Update the Epilepsy Warnings mod to v2.0.0 or newer." }, 404);
    }
    try {
      switch (route) {
        case "GET /list": return await list(env);
        case "POST /report": return await report(await readBody(request), env);
        case "POST /review/count": return await reviewCount(await readBody(request), env);
        case "POST /review/list": return await reviewList(await readBody(request), env);
        case "POST /review/decide": return await decide(await readBody(request), env);
        default: throw new ApiError(404, "Not found");
      }
    } catch (error) {
      if (error instanceof ApiError) return json({ error: error.message }, error.status);
      console.error(error);
      return json({ error: "Something went wrong on the server" }, 500);
    }
  },
};

async function readBody(request) {
  const text = await request.text();
  if (text.length > MAX_BODY) throw new ApiError(413, "Request too large");
  try {
    const body = JSON.parse(text);
    if (body && typeof body === "object") return body;
  } catch {}
  throw new ApiError(400, "Invalid request");
}

/** Asks Argon who the token belongs to. Never trust an account ID sent by the client. */
async function authenticate(body, env) {
  if (typeof body.token !== "string" || !body.token) throw new ApiError(401, "You need to be logged in");
  const response = await fetch(`${env.ARGON_URL}/v2/token/validate`, {
    method: "POST",
    headers: { "Content-Type": "application/json" },
    body: JSON.stringify({ token: body.token }),
  }).catch(() => null);
  if (!response?.ok) throw new ApiError(502, "Could not verify your account, try again later");
  const { valid, account_data: account } = await response.json();
  if (!valid || !(account?.account_id > 0)) throw new ApiError(401, "Could not verify your account");
  return { id: account.account_id, username: String(account.username) };
}

async function authenticateReviewer(body, env) {
  const account = await authenticate(body, env);
  if (!reviewers(env).includes(account.id)) throw new ApiError(403, "You are not a reviewer");
  return account;
}

async function list(env) {
  if (!listCache || Date.now() - listCache.at > LIST_MEMORY_MS) {
    const row = await env.DB.prepare("SELECT levels FROM snapshot").first();
    listCache = { at: Date.now(), levels: JSON.parse(row.levels) };
  }
  return json(
    { levels: listCache.levels, reviewers: reviewers(env) },
    200,
    { "Cache-Control": "public, max-age=3600" },
  );
}

async function report(body, env) {
  const levelId = body.level_id;
  if (!Number.isInteger(levelId) || levelId < 1 || levelId > 2 ** 31 - 1) throw new ApiError(400, "Invalid level ID");
  const reason = typeof body.reason === "string" ? body.reason.replace(/[\x00-\x1f\x7f]+/g, " ").trim() : "";
  if (reason.length < MIN_REASON) throw new ApiError(400, "Please describe what is seizure-inducing");
  if (reason.length > MAX_REASON) throw new ApiError(400, `The reason can be at most ${MAX_REASON} characters`);

  const account = await authenticate(body, env);
  const dayAgo = Math.floor(Date.now() / 1000) - 86400;
  const state = await env.DB.prepare(`SELECT
      EXISTS (SELECT 1 FROM bans WHERE account_id = ?1) AS banned,
      EXISTS (SELECT 1 FROM levels WHERE id = ?2) AS listed,
      (SELECT COUNT(*) FROM reports WHERE account_id = ?1 AND created_at > ?3) AS recent`)
    .bind(account.id, levelId, dayAgo).first();
  if (state.banned) throw new ApiError(403, "You are banned from sending reports");
  if (state.listed) throw new ApiError(409, "This level already has a warning");
  if (state.recent >= REPORTS_PER_DAY) throw new ApiError(429, "You have sent too many reports today");

  const { meta } = await env.DB.prepare(
    "INSERT OR IGNORE INTO reports (level_id, account_id, username, reason) VALUES (?, ?, ?, ?)",
  ).bind(levelId, account.id, account.username, reason).run();
  if (!meta.changes) throw new ApiError(409, "You already reported this level");
  return json({ ok: true }, 201);
}

/** Sent once per game launch by reviewers' games, for the "reports are waiting" popup */
async function reviewCount(body, env) {
  await authenticateReviewer(body, env);
  const row = await env.DB.prepare("SELECT COUNT(*) AS pending FROM reports WHERE status = 'pending'").first();
  return json({ pending: row.pending });
}

async function reviewList(body, env) {
  await authenticateReviewer(body, env);
  const { results } = await env.DB.prepare(
    `SELECT id, level_id, account_id, username, reason, created_at
     FROM reports WHERE status = 'pending' ORDER BY id LIMIT 50`,
  ).all();
  return json({ reports: results });
}

async function decide(body, env) {
  const { id, action } = body;
  if (!Number.isInteger(id)) throw new ApiError(400, "Invalid report");
  if (!["accept", "deny", "ban"].includes(action)) throw new ApiError(400, "Invalid action");
  const reviewer = await authenticateReviewer(body, env);

  const target = await env.DB.prepare("SELECT account_id FROM reports WHERE id = ? AND status = 'pending'").bind(id).first();
  if (!target) throw new ApiError(409, "This report was already decided");
  if (action === "ban" && reviewers(env).includes(target.account_id)) throw new ApiError(400, "Reviewers can't be banned");

  // Every statement only acts on a report that is still pending, so two reviewers can't both decide it
  const pending = "FROM reports WHERE id = ?1 AND status = 'pending'";
  const close = (status, where) => env.DB.prepare(
    `UPDATE reports SET status = '${status}', decided_at = unixepoch(), decided_by = ?2 WHERE status = 'pending' AND ${where}`,
  ).bind(id, reviewer.id);

  let statements;
  if (action === "accept") {
    statements = [
      env.DB.prepare(`INSERT OR IGNORE INTO levels (id, added_by) SELECT level_id, ?2 ${pending}`).bind(id, reviewer.id),
      env.DB.prepare("UPDATE snapshot SET levels = (SELECT json_group_array(id) FROM levels)"),
      close("accepted", `level_id = (SELECT level_id ${pending})`),
    ];
  } else if (action === "ban") {
    statements = [
      env.DB.prepare(`INSERT OR IGNORE INTO bans (account_id, username, banned_by) SELECT account_id, username, ?2 ${pending}`)
        .bind(id, reviewer.id),
      close("banned", `account_id = (SELECT account_id ${pending})`),
    ];
  } else {
    statements = [close("denied", "id = ?1")];
  }
  const results = await env.DB.batch(statements);
  if (!results.at(-1).meta.changes) throw new ApiError(409, "This report was already decided");
  listCache = null;
  return json({ ok: true });
}
