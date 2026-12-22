// Runs the real Worker locally against a throwaway database and a fake Argon server.
import { after, before, test } from "node:test";
import assert from "node:assert/strict";
import { execFileSync } from "node:child_process";
import { mkdtempSync, rmSync } from "node:fs";
import { createServer } from "node:http";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { unstable_startWorker } from "wrangler";

const REVIEWER = 26799928;
const state = mkdtempSync(join(tmpdir(), "epilepsy-warnings-"));
let argon, worker;

before(async () => {
  // Token "<id>" belongs to account <id>; anything else is invalid
  argon = createServer(async (req, res) => {
    let text = "";
    for await (const chunk of req) text += chunk;
    const id = Number(JSON.parse(text).token);
    res.setHeader("Content-Type", "application/json");
    res.end(JSON.stringify(id ? { valid: true, account_data: { account_id: id, user_id: id, username: `player${id}` } } : { valid: false, account_data: null }));
  }).listen(0, "127.0.0.1");
  await new Promise((resolve) => argon.once("listening", resolve));
  execFileSync("npx", ["wrangler", "d1", "migrations", "apply", "DB", "--local", "--persist-to", state], { stdio: "pipe", env: { ...process.env, CI: "1" } });
  worker = await unstable_startWorker({
    config: "wrangler.json",
    bindings: { ARGON_URL: { type: "plain_text", value: `http://127.0.0.1:${argon.address().port}` } },
    dev: { persist: state, server: { port: 0 }, inspector: false, logLevel: "error" },
  });
  await worker.ready;
});

after(async () => {
  await worker?.dispose();
  argon?.close();
  rmSync(state, { recursive: true, force: true });
});

const call = async (path, body) => {
  const res = await worker.fetch(`http://localhost${path}`, body && { method: "POST", body: JSON.stringify(body) });
  return { status: res.status, ...(await res.json()) };
};
const report = (token, level_id, reason = "Fast flashing red and white") => call("/report", { token: String(token), level_id, reason });
const count = async (token = REVIEWER) => call("/review/count", { token: String(token) });
const pending = async () => (await call("/review/list", { token: String(REVIEWER) })).reports;
const decide = (id, action, token = REVIEWER) => call("/review/decide", { token: String(token), id, action });

test("list has the imported levels", async () => {
  const list = await call("/list");
  assert.equal(list.levels.length, 105);
  assert.ok(list.levels.includes(4284013));
  assert.deepEqual(list.reviewers, [REVIEWER]);
});

test("old /id/ requests get the shutdown message", async () => {
  const res = await call("/id/4284013");
  assert.equal(res.status, 404);
  assert.match(res.error, /v2\.0\.0/);
});

test("reports need a valid login and sensible input", async () => {
  assert.equal((await report("nope", 1000)).status, 401);
  assert.equal((await call("/report", { level_id: 1000, reason: "Fast flashing lights" })).status, 401);
  assert.equal((await report(5, -1)).status, 400);
  assert.equal((await report(5, "1; DROP TABLE levels")).status, 400);
  assert.equal((await report(5, 1000, "bad")).status, 400);
  assert.equal((await report(5, 1000, "x".repeat(301))).status, 400);
  assert.equal((await report(5, 4284013)).status, 409);
  assert.equal((await call("/review/list", { token: "5" })).status, 403);
  assert.equal((await decide(1, "accept", 5)).status, 403);
});

test("accept adds the level and closes every report for it", async () => {
  assert.equal((await report(5, 1001)).status, 201);
  assert.equal((await report(5, 1001)).status, 409);
  assert.equal((await report(6, 1001)).status, 201);
  assert.equal((await count()).pending, 2);
  assert.equal((await count(5)).status, 403);
  const reports = await pending();
  assert.equal(reports.length, 2);
  assert.equal(reports[0].username, "player5");
  assert.equal((await decide(reports[0].id, "accept")).status, 200);
  assert.equal((await decide(reports[1].id, "deny")).status, 409);
  assert.equal((await pending()).length, 0);
  assert.equal((await count()).pending, 0);
  assert.ok((await call("/list")).levels.includes(1001));
});

test("deny leaves the list alone and allows a new report", async () => {
  await report(5, 1002);
  await decide((await pending())[0].id, "deny");
  assert.ok(!(await call("/list")).levels.includes(1002));
  assert.equal((await report(5, 1002)).status, 201);
  await decide((await pending())[0].id, "deny");
});

test("ban drops all of the player's reports and blocks new ones", async () => {
  await report(7, 1003);
  await report(7, 1004);
  await report(8, 1003);
  const [first] = await pending();
  assert.equal((await decide(first.id, "ban")).status, 200);
  const left = await pending();
  assert.deepEqual(left.map((r) => r.account_id), [8]);
  assert.equal((await report(7, 1005)).status, 403);
  await decide(left[0].id, "deny");
});

test("reviewers can't be banned", async () => {
  await report(REVIEWER, 1006);
  const [own] = await pending();
  assert.equal((await decide(own.id, "ban")).status, 400);
  await decide(own.id, "deny");
});

test("ten reports a day per player", async () => {
  for (let i = 0; i < 10; i++) assert.equal((await report(9, 2000 + i)).status, 201);
  assert.equal((await report(9, 2010)).status, 429);
});
