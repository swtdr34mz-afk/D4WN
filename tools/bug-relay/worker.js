// D4WN bug-report relay (Cloudflare Worker). D4WN posts {title, body, name, version, os, log} here; the worker
// opens a new thread in the Discord bug-reports forum. The webhook stays secret (env.DISCORD_WEBHOOK), mentions are
// switched off, sizes are capped, and each address may send a few reports per hour.
const GUILD = "1575084208001523804";   // the SWTD Discord server (not secret)
const seen = new Map();   // ip -> [timestamps] (per worker instance; enough to stop casual spam)

const shared = new Map();  // ip -> [timestamps] for /share

// SHARE (4AM, K1T): {kind, name, who, line, note, version, fileName, file (base64), image (base64 png)} -> a post in the
// Discord presets channel with the panel picture and the preset file. Webhook: env.DISCORD_PRESETS_WEBHOOK (secret).
async function share(req, env, ip) {
  if (!env.DISCORD_PRESETS_WEBHOOK && !env.DISCORD_BOT_TOKEN) return new Response("sharing is not set up", { status: 501 });
  const now = Date.now(), hour = 3600_000;
  const list = (shared.get(ip) || []).filter(t => now - t < hour);
  if (list.length >= 10) return new Response("too many shares, try again later", { status: 429 });
  list.push(now); shared.set(ip, list);
  let r;
  try { r = await req.json(); } catch { return new Response("bad request", { status: 400 }); }
  const clip = (s, n) => String(s || "").replace(/@(everyone|here)/g, "@\u200b$1").slice(0, n);
  const kind = ["4AM", "K1T"].includes(r.kind) ? r.kind : "";
  const name = clip(r.name, 60).trim();
  if (!kind || !name || !r.file) return new Response("kind, name and file needed", { status: 400 });
  const ext = kind === "4AM" ? ".4am" : ".k1t";
  const fileName = (clip(r.fileName, 80).replace(/[^\w .-]/g, "_").trim() || "preset") .replace(/\.(4am|k1t)$/i, "") + ext;
  let file, image;
  try {
    file = Uint8Array.from(atob(r.file), c => c.charCodeAt(0));
    image = r.image ? Uint8Array.from(atob(r.image), c => c.charCodeAt(0)) : null;
  } catch { return new Response("bad data", { status: 400 }); }
  if (file.length > 512 * 1024 || (image && image.length > 7 * 1024 * 1024)) return new Response("too big", { status: 413 });
  const lines = [
    `**${kind} · ${name}**`,
    clip(r.line, 300).trim(),
    clip(r.note, 200).trim(),
    `by ${clip(r.who, 40).trim() || "anonymous"}  ·  D4WN ${clip(r.version, 20)}`,
    kind === "4AM" ? "_Load it: 4AM preset menu → Load a preset file ..._" : "_Load it: K1T panel → LOAD_",
  ].filter(Boolean);
  // the forum's post for this instrument ("4AM", "K1T"): shared sounds land there as replies
  const thread = kind === "4AM" ? env.PRESETS_THREAD_4AM : env.PRESETS_THREAD_K1T;
  const post = async (asThread) => {
    const form = new FormData();
    const payload = { content: lines.join("\n").slice(0, 1990), allowed_mentions: { parse: [] } };
    if (asThread && !thread) payload.thread_name = `${kind} · ${name}`.slice(0, 100);
    form.append("payload_json", JSON.stringify(payload));
    form.append("files[0]", new Blob([file], { type: "application/octet-stream" }), fileName);
    if (image) form.append("files[1]", new Blob([image], { type: "image/png" }), fileName.replace(/\.\w+$/, ".png"));
    if (env.DISCORD_PRESETS_WEBHOOK)
      return fetch(env.DISCORD_PRESETS_WEBHOOK + "?wait=true" + (thread ? "&thread_id=" + thread : ""), { method: "POST", body: form });
    // no webhook: the bot posts (it needs a thread to post into)
    if (!thread) return new Response("no thread", { status: 501 });
    return fetch(`https://discord.com/api/v10/channels/${thread}/messages`, { method: "POST", body: form, headers: { Authorization: "Bot " + env.DISCORD_BOT_TOKEN } });
  };
  let res = await post(true);
  if (res.status === 400 && !thread) res = await post(false);   // a normal text channel: just the post
  return new Response(res.ok ? "ok" : "discord said " + res.status, { status: res.ok ? 200 : 502 });
}

export default {
  async fetch(req, env) {
    if (req.method !== "POST") return new Response("D4WN bug relay", { status: 200 });
    const ip = req.headers.get("CF-Connecting-IP") || "?";
    if (new URL(req.url).pathname === "/share") return share(req, env, ip);
    const now = Date.now(), hour = 3600_000;
    const list = (seen.get(ip) || []).filter(t => now - t < hour);
    if (list.length >= 5) return new Response("too many reports, try again later", { status: 429 });
    list.push(now); seen.set(ip, list);

    let r;
    try { r = await req.json(); } catch { return new Response("bad request", { status: 400 }); }
    const clip = (s, n) => String(s || "").replace(/@(everyone|here)/g, "@​$1").slice(0, n);
    const title = clip(r.title, 80).trim();
    const body = clip(r.body, 1500).trim();
    if (!title || !body) return new Response("title and text needed", { status: 400 });

    const lines = [
      body,
      "",
      `**From:** ${clip(r.name, 40) || "anonymous"}`,
      `**D4WN:** ${clip(r.version, 20)}  ·  **OS:** ${clip(r.os, 60)}`,
    ];
    const log = clip(r.log, 1200);
    if (log) lines.push("```\n" + log + "\n```");

    const res = await fetch(env.DISCORD_WEBHOOK + "?wait=true", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({
        thread_name: `D4WN · ${title}`.slice(0, 100),
        content: lines.join("\n").slice(0, 1990),
        allowed_mentions: { parse: [] },
      }),
    });
    if (!res.ok) return new Response("discord said " + res.status, { status: 502 });
    // the answer is the link to the new thread: D4WN offers it as OPEN MY REPORT (older versions just see 200)
    let url = "ok";
    try { const m = await res.json(); if (m.channel_id) url = `https://discord.com/channels/${GUILD}/${m.channel_id}`; } catch {}
    return new Response(url, { status: 200 });
  },
};
