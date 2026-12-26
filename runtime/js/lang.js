// SPDX-License-Identifier: AGPL-3.0-only
// Which language the game is in, and how numbers, dates and plurals are written in it.
//
// The game takes its language from localStorage.prLang and writes it there itself: the one it
// detected as well as one picked in its settings. So <data>/language.txt keeps what was picked
// ("chosen="), for the online and the offline game alike and for the app's own texts (src/lang.c).
// Without a pick the game follows the console's language, also when that changes; picking the
// console's own language goes back to following it.
(function (g) {
  "use strict";
  const N = g.__native, rt = g.__rt;
  const FILE = "language.txt";
  const mode = String(N.baseURL || "").startsWith("https://offline.invalid") ? "offline" : "online";

  // ---------------------------------------------------------------- the choice
  const rec = { chosen: "", seen: "" };
  for (const line of String(N.readFile(FILE) || "").split("\n")) {
    const i = line.indexOf("=");
    if (i > 0 && line.slice(0, i) in rec) rec[line.slice(0, i)] = line.slice(i + 1).trim();
  }
  const save = () => N.writeFile(FILE, "chosen=" + rec.chosen + "\nseen=" + rec.seen + "\n");
  const CODE = /^[A-Za-z]{2,3}(-[A-Za-z0-9]{2,8})*$/;
  if (!CODE.test(rec.chosen)) rec.chosen = "";
  const consoleLang = N.consoleLang || "en";
  // Before this file existed: English was what everybody got, any other language was a pick.
  const had = g.localStorage.getItem("prLang");
  if (!rec.seen.split(",").includes(mode)) {
    rec.seen = rec.seen ? rec.seen + "," + mode : mode;
    if (!rec.chosen && had && CODE.test(had) && !/^en\b/.test(had) && had !== consoleLang) rec.chosen = had;
    save();
  }
  rt.lang = rec.chosen || consoleLang;
  if (had !== rt.lang) g.localStorage.setItem("prLang", rt.lang);
  N.setLang(rt.lang);
  N.log("[lang] game: " + rt.lang + (rec.chosen ? " (picked in the game)" : " (the console's)") + (had && had !== rt.lang ? ", was " + had : ""));
  // The game's settings (it reloads the page after a pick). Its start writes the detected language
  // too, before its renderer exists: that is no pick.
  rt.onGameLang = (lang) => {
    if (!rt.renderer || !CODE.test(lang)) return;
    const chosen = lang === consoleLang ? "" : lang;
    if (chosen === rec.chosen) return;
    rec.chosen = chosen;
    N.log("[lang] picked in the game: " + lang + (chosen ? "" : " (the console's: follows it again)"));
    save();
  };

  // ---------------------------------------------------------------- Intl
  // core.js has English; here the plural forms (i18next asks for them: Russian "few" and "many"
  // showed as "other" before) and the notation of the game's languages, as CLDR has them.
  const LOCALES = { en: "en-US", fr: "fr-FR", de: "de-DE", it: "it-IT", ko: "ko-KR", ja: "ja-JP", "zh-Hans": "zh-CN", "zh-Hant": "zh-TW" };
  rt.locale = LOCALES[rt.lang] || rt.lang;
  const base = (l) => { l = String(Array.isArray(l) ? l[0] : l || rt.locale); return l === "es-419" ? l : l.split("-")[0].toLowerCase(); };

  const million = (n) => n !== 0 && Number.isInteger(n) && n % 1e6 === 0;
  const slavic = (n, one) => {
    if (!Number.isInteger(n)) return "other";
    const t = n % 10, h = n % 100;
    return one(n, t, h) ? "one" : t >= 2 && t <= 4 && (h < 12 || h > 14) ? "few" : "many";
  };
  const plain = (n) => (n === 1 ? "one" : "other"), none = () => "other";
  const romance = (n) => (n === 1 ? "one" : million(n) ? "many" : "other");
  const upTo2 = (n) => (n < 2 ? "one" : million(n) ? "many" : "other");
  const east = (n) => slavic(n, (_, t, h) => t === 1 && h !== 11);
  const CARDINAL = {
    es: romance, "es-419": romance, it: romance, ca: romance, fr: upTo2, pt: upTo2, ru: east, uk: east,
    pl: (n) => slavic(n, (m) => m === 1), hi: (n) => (n <= 1 ? "one" : "other"), da: (n) => (n > 0 && n < 2 ? "one" : "other"),
    tl: (n) => (Number.isInteger(n) ? n <= 3 && n > 0 || ![4, 6, 9].includes(n % 10) : !/[469]$/.test(String(n))) ? "one" : "other",
    ko: none, ja: none, zh: none, th: none, id: none, vi: none,
  };
  const first = (n) => (n === 1 ? "one" : "other");
  const ORDINAL = {
    fr: first, vi: first, tl: first, it: (n) => ([8, 11, 80, 800].includes(n) ? "many" : "other"),
    ca: (n) => (n === 1 || n === 3 ? "one" : n === 2 ? "two" : n === 4 ? "few" : "other"),
    uk: (n) => (n % 10 === 3 && n % 100 !== 13 ? "few" : "other"),
    hi: (n) => (n === 1 ? "one" : n === 2 || n === 3 ? "two" : n === 4 ? "few" : n === 6 ? "many" : "other"),
    sv: (n) => ((n % 10 === 1 || n % 10 === 2) && n % 100 !== 11 && n % 100 !== 12 ? "one" : "other"),
  };
  const PR = g.Intl.PluralRules, ORDER = ["zero", "one", "two", "few", "many", "other"];
  const probe = [0, 1, 2, 3, 4, 5, 6, 8, 11, 12, 13, 14, 21, 22, 1e6];
  g.Intl.PluralRules = class PluralRules extends PR {
    constructor(locale, opts) {
      super(locale, opts);
      const b = base(this.locale);
      if (b !== "en") this.rule = this.type === "ordinal" ? ORDINAL[b] || none : CARDINAL[b] || plain;
    }
    select(n) { return this.rule ? this.rule(Math.abs(Number(n))) : super.select(n); }
    resolvedOptions() {
      const o = super.resolvedOptions();
      if (this.rule) { const c = new Set(probe.map(this.rule)); c.add("other"); o.pluralCategories = ORDER.filter((k) => c.has(k)); }
      return o;
    }
  };

  // [thousands, decimals, digits a number needs to be grouped]; others write numbers as English does.
  const SP = "\u00a0", dot = [".", ",", 4], space = [SP, ",", 4];
  const NUMBERS = { es: [".", ",", 5], it: [".", ",", 5], pl: [SP, ",", 5], de: dot, pt: dot, ca: dot, eu: dot, tr: dot, id: dot, vi: dot, da: dot, fr: space, ru: space, uk: space, sv: space };
  const NF = g.Intl.NumberFormat;
  g.Intl.NumberFormat = class NumberFormat extends NF {
    format(n) {
      const s = super.format(n), f = NUMBERS[base(this.locale)];
      if (!f) return s;
      const small = f[2] === 5 && /^\D*\d,\d{3}(\.|$)/.test(s);
      return s.replace(/[.,]/g, (c) => (c === "." ? f[1] : small ? "" : f[0]));
    }
  };
  const number = Object.create(null);
  Number.prototype.toLocaleString = function (locale, opts) {
    if (opts) return new g.Intl.NumberFormat(locale, opts).format(this);
    const l = locale === undefined ? rt.locale : String(locale);
    return (number[l] || (number[l] = new g.Intl.NumberFormat(l))).format(this);
  };

  // Dates: y, m, d as they are, M and D with two digits. Times: 24 hours unless there are day halves.
  const dmy = "d/m/y", DMY = "D/M/y", ymd = "y/m/d", dots = "D.M.y";
  const DATES = { es: dmy, "es-419": dmy, ca: dmy, id: dmy, hi: dmy, vi: dmy, th: dmy, fr: DMY, it: DMY, pt: DMY, de: "d.m.y", da: "d.m.y",
    pl: "d.M.y", tr: dots, ru: dots, uk: dots, sv: "y-M-D", eu: ymd, ja: ymd, zh: ymd, ko: "y. m. d.", tl: "m/d/y" };
  const HALVES = { "es-419": ["", " a.m.", " p.m."], hi: ["", " am", " pm"], tl: ["", " AM", " PM"], ko: ["pre", "\uc624\uc804 ", "\uc624\ud6c4 "] };
  const COMMA = new Set(["es", "es-419", "de", "it", "pt", "ru", "uk", "pl", "id", "hi", "da", "tl"]);
  const two = (n) => String(n).padStart(2, "0");
  const date = (d, b) => DATES[b].replace(/[ymdMD]/g, (c) => {
    const y = d.getFullYear() + (b === "th" ? 543 : 0), m = d.getMonth() + 1, day = d.getDate();
    return c === "y" ? y : c === "m" ? m : c === "d" ? day : c === "M" ? two(m) : two(day);
  });
  const time = (d, b) => {
    const h = d.getHours(), half = HALVES[b], sep = b === "id" || b === "da" ? "." : ":";
    const t = (half ? h % 12 || 12 : two(h)) + sep + two(d.getMinutes()) + sep + two(d.getSeconds());
    return !half ? t : half[0] ? half[h < 12 ? 1 : 2] + t : t + half[h < 12 ? 1 : 2];
  };
  const both = (d, b) => (b === "vi" ? time(d, b) + " " + date(d, b) : date(d, b) + (COMMA.has(b) ? ", " : " ") + time(d, b));
  for (const [name, make] of [["toLocaleDateString", date], ["toLocaleTimeString", time], ["toLocaleString", both]]) {
    const english = Date.prototype[name];
    Object.defineProperty(Date.prototype, name, { configurable: true, writable: true, value: function (locale, opts) {
      const b = base(locale);
      return DATES[b] && !isNaN(this) ? make(this, b) : english.call(this, locale, opts);
    } });
  }
})(globalThis);
