import { ApiError, json, readJsonBody } from "./http.js";
import { getList } from "./levels.js";
import { createReport } from "./reports.js";
import { countPending, decide, listPending } from "./review.js";

const ROUTES = {
  "GET /list": (request, env) => getList(env),
  "POST /report": async (request, env) => createReport(await readJsonBody(request), env),
  "POST /review/count": async (request, env) => countPending(await readJsonBody(request), env),
  "POST /review/list": async (request, env) => listPending(await readJsonBody(request), env),
  "POST /review/decide": async (request, env) => decide(await readJsonBody(request), env),
};

// Mod versions before v2.0.0 request /id/<level> for every level they open
const isOldModRequest = (method, path) => method === "GET" && path.startsWith("/id/");

export default {
  async fetch(request, env) {
    const { pathname } = new URL(request.url);
    if (isOldModRequest(request.method, pathname)) {
      return json({ error: "This API was shut down. Update the Epilepsy Warnings mod to v2.0.0 or newer." }, 404);
    }

    try {
      const handler = ROUTES[`${request.method} ${pathname}`];
      if (!handler) throw new ApiError(404, "Not found");
      return await handler(request, env);
    } catch (error) {
      if (error instanceof ApiError) return json({ error: error.message }, error.status);
      console.error(error);
      return json({ error: "Something went wrong on the server" }, 500);
    }
  },
};
