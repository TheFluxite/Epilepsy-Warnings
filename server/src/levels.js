import { reviewerIds } from "./auth.js";
import { json } from "./http.js";

const MEMORY_CACHE_MS = 60_000;

let cache = null;

export function forgetCachedList() {
  cache = null;
}

/** The whole list lives in one prebuilt row, so serving it reads a single row */
export async function getList(env) {
  if (!cache || Date.now() - cache.at > MEMORY_CACHE_MS) {
    const row = await env.DB.prepare("SELECT levels FROM snapshot").first();
    cache = { at: Date.now(), levels: JSON.parse(row.levels) };
  }
  return json({ levels: cache.levels, reviewers: reviewerIds(env) }, 200, { "Cache-Control": "public, max-age=3600" });
}
