// Talks to Supabase over its REST interface. Access rules live in the database
// (backend/schema.sql); nothing here grants anything.
"use strict";

const Api = (() => {
  const { url, key } = window.AGRINODE_CONFIG || {};
  const STORE = "agrinode-session";
  const TIMEOUT_MS = 20000;  // a request that hangs must not stop the automatic refresh
  let session = null;

  const remember = (s) => {
    session = s;
    try {
      if (s) localStorage.setItem(STORE, JSON.stringify(s));
      else localStorage.removeItem(STORE);
    } catch { /* private window: stay signed in until the tab closes */ }
  };
  try { session = JSON.parse(localStorage.getItem(STORE)); } catch { session = null; }

  async function token(grant, body) {
    const res = await fetch(`${url}/auth/v1/token?grant_type=${grant}`, {
      method: "POST",
      headers: { apikey: key, "Content-Type": "application/json" },
      body: JSON.stringify(body),
      signal: AbortSignal.timeout(TIMEOUT_MS),
    });
    const data = await res.json().catch(() => ({}));
    if (!res.ok) throw Object.assign(new Error(data.error_description || data.msg || "Sign-in failed"), { status: res.status });
    remember({
      access: data.access_token,
      refresh: data.refresh_token,
      expires: Date.now() + data.expires_in * 1000,
      user: { id: data.user.id, email: data.user.email },
    });
  }

  // One refresh at a time: a refresh token can be used only once.
  let refreshing = null;
  function refresh() {
    refreshing ||= token("refresh_token", { refresh_token: session.refresh })
      .catch((error) => {
        if (error.status >= 400 && error.status < 500) { remember(null); location.reload(); }
        throw error;
      })
      .finally(() => { refreshing = null; });
    return refreshing;
  }

  async function request(path, options = {}) {
    if (!session) throw new Error("Not signed in");
    if (Date.now() > session.expires - 60000) await refresh();
    const res = await fetch(url + path, {
      signal: AbortSignal.timeout(TIMEOUT_MS),
      ...options,
      headers: {
        apikey: key,
        Authorization: `Bearer ${session.access}`,
        "Content-Type": "application/json",
        ...options.headers,
      },
    });
    const text = await res.text();
    const data = text ? JSON.parse(text) : null;
    if (!res.ok) throw new Error((data && (data.message || data.error)) || `Server replied ${res.status}`);
    return data;
  }

  const post = (path, body) => request(path, { method: "POST", body: JSON.stringify(body) });
  const enc = encodeURIComponent;

  return {
    configured: Boolean(url && key),
    user: () => session && session.user,
    signIn: (email, password) => token("password", { email, password }),
    async signOut() {
      try { await request("/auth/v1/logout", { method: "POST" }); } catch { /* already gone */ }
      remember(null);
    },
    async role() {
      const rows = await request(`/rest/v1/members?select=role&user_id=eq.${enc(session.user.id)}`);
      return rows.length ? rows[0].role : null;
    },
    nodes: () => request("/rest/v1/nodes?select=*&order=id"),
    async latest(node) {
      return (await request(`/rest/v1/readings?node_id=eq.${enc(node)}&order=ts.desc&limit=1`))[0] || null;
    },
    async position(node) {
      return (await request(`/rest/v1/readings?node_id=eq.${enc(node)}&lat=not.is.null&order=ts.desc&limit=1&select=lat,lon,alt_m,loc_source,loc_acc_m,ts`))[0] || null;
    },
    series: (node, from, to, bucket) => post("/rest/v1/rpc/readings_series", { p_node: node, p_from: from, p_to: to, p_bucket_s: bucket }),
    health: (node, from, to) => post("/rest/v1/rpc/node_health", { p_node: node, p_from: from, p_to: to }),
    // Raw records, newest first, at most `limit`. The server returns 1000 per request.
    async records(node, from, to, limit) {
      const all = [];
      while (all.length < limit) {
        const page = await request(
          `/rest/v1/readings?node_id=eq.${enc(node)}&ts=gte.${enc(from)}&ts=lte.${enc(to)}&order=ts.desc,id.desc` +
          `&limit=${Math.min(1000, limit - all.length)}&offset=${all.length}`);
        all.push(...page);
        if (page.length < 1000) break;
      }
      return all;
    },
    async saveSettings(node, values) {
      const rows = await request(`/rest/v1/nodes?id=eq.${enc(node)}`, {
        method: "PATCH", headers: { Prefer: "return=representation" }, body: JSON.stringify(values),
      });
      if (!rows.length) throw new Error("Only an admin can change settings.");
      return rows[0];
    },
    async setLive(node, until) {
      const rows = await request(`/rest/v1/nodes?id=eq.${enc(node)}`, {
        method: "PATCH", headers: { Prefer: "return=representation" }, body: JSON.stringify({ live_until: until }),
      });
      if (!rows.length) throw new Error("Only an admin can change live mode.");
      return rows[0];
    },
    // Newest photos with temporary links (private bucket).
    async photos(node, limit) {
      const files = await post("/storage/v1/object/list/photos", {
        prefix: `${node}/`, limit, offset: 0, sortBy: { column: "name", order: "desc" },
      });
      const names = files.filter((f) => f.name.endsWith(".jpg")).map((f) => f.name);
      if (!names.length) return [];
      const signed = await post("/storage/v1/object/sign/photos", { expiresIn: 3600, paths: names.map((n) => `${node}/${n}`) });
      return signed.map((s, i) => ({ name: names[i], link: s.signedURL ? `${url}/storage/v1${s.signedURL}` : null }))
        .filter((p) => p.link);
    },
  };
})();
