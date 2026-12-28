    // ---- Authenticated private DLL delivery ----
    // Device tokens are short-lived. Re-check the underlying active licence on every fetch
    // so revocation/expiry takes effect immediately instead of waiting for token expiry.
    if (url.pathname === "/api/dll" && request.method === "POST") {
      const m = /^Bearer ([0-9a-f]{64})$/.exec(request.headers.get("Authorization") || "");
      if (!m) return reply({ error: "Not authenticated" }, 401, origin, env);
      const tokenHash = await sha256(m[1]);
      const row = await env.LICENSES.prepare(
        "SELECT hwid_hash, plan, expires_at FROM device_tokens WHERE token_hash = ?"
      ).bind(tokenHash).first();
      if (!row || Date.parse(row.expires_at) <= Date.now())
        return reply({ error: "Session expired. Please sign in again." }, 401, origin, env);

      const body = await readJson(request);
      if (!validHwid(body?.hwid) || await hashHwid(body.hwid) !== row.hwid_hash)
        return reply({ error: "This isn't the device that signed in." }, 403, origin, env);

      // Only D1-backed active licences are eligible for private binary delivery.
      const activeLicense = await env.LICENSES.prepare(
        "SELECT key_hash FROM licenses WHERE hwid_hash = ? AND plan = ? AND status = 'active' AND (expires_at IS NULL OR expires_at > ?) LIMIT 1"
      ).bind(row.hwid_hash, row.plan, nowIso()).first();
      if (!activeLicense)
        return reply({ error: "The licence is expired, revoked or no longer active." }, 403, origin, env);

      if (!await rateLimit(env, `dll:${row.hwid_hash}`, 30, 3600))
        return reply({ error: "Download rate limit reached. Try again later." }, 429, origin, env);
      if (!env.DLL) return reply({ error: "Build storage is not configured" }, 503, origin, env);
      const object = await env.DLL.get("menu.dll");
      if (!object) return reply({ error: "No build has been uploaded yet" }, 404, origin, env);
      const digest = String(object.customMetadata?.sha256 || "").toLowerCase();
      if (!/^[a-f0-9]{64}$/.test(digest))
        return reply({ error: "The stored build is missing valid integrity metadata" }, 503, origin, env);

      const headers = new Headers(corsHeaders(origin, env));
      headers.set("Content-Type", "application/octet-stream");
      headers.set("Content-Length", String(object.size));
      headers.set("Content-Disposition", 'attachment; filename="MenuDLL.dll"');
      headers.set("X-Content-SHA256", digest);
      headers.set("Cache-Control", "private, no-store, max-age=0");
      headers.set("Pragma", "no-cache");
      return new Response(object.body, { status: 200, headers });
    }
