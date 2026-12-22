const MAX_BODY_LENGTH = 8192;

export class ApiError extends Error {
  constructor(status, message) {
    super(message);
    this.status = status;
  }
}

export const json = (data, status = 200, headers = {}) => Response.json(data, { status, headers });

export async function readJsonBody(request) {
  const text = await request.text();
  if (text.length > MAX_BODY_LENGTH) throw new ApiError(413, "Request too large");
  try {
    const body = JSON.parse(text);
    if (body && typeof body === "object") return body;
  } catch {}
  throw new ApiError(400, "Invalid request");
}
