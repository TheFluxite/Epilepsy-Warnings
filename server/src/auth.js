import { ApiError } from "./http.js";

export const reviewerIds = (env) => env.REVIEWERS.split(",").map(Number).filter(Boolean);

/** Asks Argon who the token belongs to. The client never gets to say which account it is. */
export async function authenticate(body, env) {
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

export async function authenticateReviewer(body, env) {
  const account = await authenticate(body, env);
  if (!reviewerIds(env).includes(account.id)) throw new ApiError(403, "You are not a reviewer");
  return account;
}
