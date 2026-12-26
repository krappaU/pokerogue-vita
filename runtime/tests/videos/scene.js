// SPDX-License-Identifier: AGPL-3.0-only
// Test page: a Phaser 4 Video object, used as PokeRogue's evolution scene does (add.video, stop, a
// scale, inside a container, play later). quarters.mp4 (made for this test with ffmpeg: 320x192, 15 fps,
// 2 s, H.264 Baseline like the game's evo_bg.mp4) shows red, green, blue and white quarters. The Vita
// decodes it (src/video_vita.c); the desktop plays the same picture from its header (src/video_sdl.c).
// Logs "[test] PASS/FAIL" lines and "[test] DONE ...".
import * as Phaser from "./phaser4.js";
globalThis.Phaser = Phaser;

const N = globalThis.__native, results = [];
function report(name, ok, info) {
  results.push(!!ok);
  console.log("[test] " + (ok ? "PASS " : "FAIL ") + name + (info ? " (" + info + ")" : ""));
}
const frame = (game) => new Promise((r) => game.events.once("postrender", r));
async function until(game, what, ms) {
  const t0 = performance.now();
  while (!what()) {
    if (performance.now() - t0 > ms) return false;
    await frame(game);
  }
  return true;
}
// The screen as it was drawn, read whole while the frame is there. Vita3K reads back nothing, and shows no
// textures the GPU drew into: there the page checks everything but the picture.
let screen, W, H, unread = "";
function pixels(name, got, want) { report(name, unread || got === want, got + unread); }
function shot(game) {
  return new Promise((r) => game.events.once("postrender", () => {
    const gl = game.renderer.gl;
    W = gl.drawingBufferWidth, H = gl.drawingBufferHeight;
    screen = new Uint8Array(W * H * 4);
    gl.readPixels(0, 0, W, H, gl.RGBA, gl.UNSIGNED_BYTE, screen);
    r();
  }));
}
// A pixel as "rgb" with 1 for bright, 0 for dark: red is "100".
function at(x, y) {
  const i = ((H - 1 - Math.round(y)) * W + Math.round(x)) * 4;
  return [0, 1, 2].map((k) => (screen[i + k] > 200 ? 1 : screen[i + k] < 60 ? 0 : "?")).join("");
}
// The middle of each quarter's outer half.
const quarters = (x, y, w, h) => [[0.25, 0.2], [0.75, 0.2], [0.25, 0.8], [0.75, 0.8]].map(([u, v]) => at(x + u * w, y + v * h)).join(" ");
const RIGHT = "100 010 001 111";

async function run() {
  const game = new Phaser.Game({
    type: Phaser.WEBGL, width: 960, height: 544, parent: document.body, banner: false,
    scene: { key: "test", preload() { this.load.video("clip", "quarters.mp4", true); } },
    render: { antialias: false, pixelArt: true },
  });
  await new Promise((r) => game.events.once("ready", r));
  const s = game.scene.getScene("test"), gl = game.renderer.gl;
  if (/SGX543/.test(String(gl.getParameter(gl.RENDERER)))) unread = ", not read back on vitaGL";
  await until(game, () => s.sys.isActive(), 20000);
  report("video: a decoder", N.video);

  // Not there yet: a stand-in that plays without a picture, while the file is fetched. (The desktop's
  // second run, see tests/run_page.sh, has it from the first.)
  const had = N.videoFileSize("video/quarters.mp4") > 0;
  const early = s.add.video(0, 0, "clip").stop().setOrigin(0).play();
  await frame(game);
  report(had ? "video: file kept from the last run" : "video: before the file is there, nothing is drawn", had || !early.videoTexture && early.isPlaying());
  early.destroy();
  report("video: file downloaded", await until(game, () => N.videoFileSize("video/quarters.mp4") > 0 && N.readFile("video/quarters.mp4.txt"), 20000));

  const back = s.add.rectangle(0, 0, 960, 544, 0x262626).setOrigin(0), box = s.add.container(100, 60);
  const v = s.add.video(0, 0, "clip").stop().setOrigin(0).setScale(0.5).setVisible(false);
  const after = s.add.rectangle(400, 0, 40, 40, 0xffff00).setOrigin(0);
  box.add([v, after]);
  let ended = 0, frames = 0;
  v.on("complete", () => ended++);
  const upload = v.requestVideoFrame;
  v.requestVideoFrame = function (now, meta) { frames++; return upload.call(this, now, meta); };
  await frame(game);
  v.setVisible(true).play();
  report("video: first frame", await until(game, () => v.videoTexture, 20000));
  await shot(game);

  report("video: size and scale", v.width === 320 && v.height === 192 && v.scaleX === 0.5, v.width + "x" + v.height + " scale " + v.scaleX);
  let q = quarters(100, 60, 160, 96);
  pixels("video: colours, the right way up", q, RIGHT);
  pixels("video: what is drawn after it is as before", at(520, 80), "110");
  // The object it replaces in the texture's id space must not be drawn over: other textures still upload.
  const c = s.textures.createCanvas("blue", 32, 32);
  c.context.fillStyle = "#0000ff";
  c.context.fillRect(0, 0, 32, 32);
  c.refresh();
  s.add.image(600, 300, "blue").setOrigin(0);
  await frame(game);
  await shot(game);
  pixels("video: textures made while it plays", at(616, 316), "001");
  report("video: plays to its end", await until(game, () => ended, 30000) && frames > 3 && !v.isPlaying(), frames + " frames");
  await shot(game);
  q = quarters(100, 60, 160, 96);
  pixels("video: the last frame stays", q, RIGHT);

  // Again, then destroyed while it plays, as when the evolution's scene closes; and once more.
  v.play();
  await until(game, () => v.isPlaying() && v.video.currentTime < 1, 5000);
  const n = frames;
  report("video: played again", await until(game, () => frames > n + 1, 20000), frames - n + " frames");
  v.destroy();
  await frame(game);
  const w = s.add.video(500, 60, "clip").setOrigin(0).play();
  report("video: another after one destroyed while playing", await until(game, () => w.videoTexture, 20000));
  await shot(game);
  q = quarters(500, 60, 320, 192);
  pixels("video: ... with its colours", q, RIGHT);
  w.setPaused(true);
  await frame(game);
  const t = w.video.currentTime;
  for (let i = 0; i < 20; i++) await frame(game);
  report("video: paused", w.video.currentTime === t);
  w.setPaused(false);
  report("video: resumed", await until(game, () => w.video.currentTime > t, 20000));
  w.destroy();
  report("video: a good end is remembered", /^\d 0\s*$/.test(N.readFile("video/memory.txt") || ""), N.readFile("video/memory.txt"));
  const e = gl.getError();
  report("video: no GL errors", e === 0, e ? "0x" + e.toString(16) : "");
  back.destroy();
  await frame(game);
  const failed = results.filter((r) => !r).length;
  console.log("[test] DONE passed=" + (results.length - failed) + " failed=" + failed);
}
run().catch((e) => { report("video: exception", false, String((e && e.stack) || e)); console.log("[test] DONE passed=0 failed=1"); });
