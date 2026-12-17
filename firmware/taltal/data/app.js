/* =====================================================================
   탈탈 TALTAL 웹 앱
   - ESP32에서 열면: 실제 기기의 /api/... 를 1초마다 불러와 화면을 그림
   - VS Code Live Server나 파일로 열면(또는 주소 뒤에 ?demo): 체험 모드
     (ESP32 없이 가짜 데이터로 똑같이 동작 → 화면 만들기·발표 대비용)
   ===================================================================== */
'use strict';

// ---------- 공통 값 ----------
const ITEMS = ['', '동전', '열쇠', '이어폰', '라이터', '클립·핀', '기타'];
const STATUS = {
  0: { name: '경고 중',   cls: 'b-open' },
  1: { name: '꺼냈어요',  cls: 'b-ok' },
  2: { name: '금속 아님', cls: 'b-false' },
  3: { name: '미확인',    cls: 'b-unc' },
  4: { name: '해결함',    cls: 'b-ok' },
  5: { name: '응답 없음', cls: 'b-noresp' },
};
const COURSES = [[30, '쾌속'], [50, '섬세'], [60, '표준'], [90, '이불'], [120, '찌든 때']];
const STATE_KO = { idle: '대기', scanning: '검사 중', passed: '통과', warning: '경고', alert: '미확인' };

const SVG_ATTR = 'viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.2" stroke-linecap="round" stroke-linejoin="round"';
const ICON = {
  idle:     `<svg ${SVG_ATTR}><path d="M5 4h14v8a7 7 0 0 1-14 0z"/><path d="M5 8h14"/></svg>`,
  scanning: `<svg ${SVG_ATTR}><circle cx="11" cy="11" r="6"/><path d="m20 20-4.5-4.5"/></svg>`,
  passed:   `<svg ${SVG_ATTR}><path d="m5 12.5 4.5 4.5L19 7.5"/></svg>`,
  warning:  `<svg ${SVG_ATTR}><path d="M12 4 2.5 20h19z"/><path d="M12 10v4.5M12 17.5h.01"/></svg>`,
  alert:    `<svg ${SVG_ATTR}><path d="M6 17v-6a6 6 0 0 1 12 0v6"/><path d="M4 17h16M10 20.5h4"/><path d="M12 2v1.5M3.5 6l1 1M20.5 6l-1 1"/></svg>`,
};

const $ = (id) => document.getElementById(id);
const esc = (s) => String(s).replace(/[&<>"']/g, (c) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' }[c]));
const nowSec = () => Math.floor(Date.now() / 1000);
const courseName = (m) => { const c = COURSES.find((x) => x[0] === m); return c ? c[1] : '사용자'; };
const sideKo = (l, r) => (l && r ? '양쪽' : l ? '왼쪽' : r ? '오른쪽' : '');
const sideFromBits = (bits) => sideKo(!!(bits & 1), !!(bits & 2));
const sideShort = (bits) => (bits === 3 ? 'L·R' : bits & 1 ? 'L' : 'R');

function setHTML(el, html) {           // 내용이 바뀔 때만 다시 그림 (깜빡임·클릭 손실 방지)
  if (el && el.__html !== html) { el.innerHTML = html; el.__html = html; }
}

// =====================================================================
//  1. 실제 기기 API (ESP32)
// =====================================================================
async function getJSON(url, timeoutMs = 2500) {
  const ctrl = new AbortController();
  const timer = setTimeout(() => ctrl.abort(), timeoutMs);
  try {
    const res = await fetch(url, { cache: 'no-store', signal: ctrl.signal });
    return await res.json();
  } finally {
    clearTimeout(timer);
  }
}

async function postForm(url, data) {
  const res = await fetch(url, {
    method: 'POST',
    headers: { 'Content-Type': 'application/x-www-form-urlencoded' },
    body: new URLSearchParams(data).toString(),
  });
  return res.json();
}

const RealApi = {
  status:       () => getJSON('api/status'),
  history:      () => getJSON('api/history'),
  settings:     () => getJSON('api/settings'),
  saveSettings: (obj) => postForm('api/settings', obj),
  command:      (cmd, params = {}) => postForm('api/command', Object.assign({ cmd }, params)),
  wash:         (action, params = {}) => postForm('api/wash', Object.assign({ action }, params)),
};

// =====================================================================
//  2. 체험 모드: 펌웨어와 같은 규칙으로 움직이는 가짜 기기
// =====================================================================
class DemoDevice {
  constructor() {
    this.state = 'idle';
    this.stateStart = Date.now();
    this.foundL = false;
    this.foundR = false;
    this.warnId = 0;
    this.weightAtWarn = 0;
    this.alertByEmpty = false;
    this.pendingSide = 0;
    this.weight = 250;
    this.events = [];
    this.washes = [];
    this.nextId = 1;
    this.wash = null;
    this.bootAt = Date.now();
    this.settings = {
      metalHoldMs: 300, weightJumpG: 100, fullG: 700, courseMin: 60, muted: false,
      nWarn: true, nUnconf: true, nFull: true, nWash: true, quietFrom: -1, quietTo: -1,
      calFactor: 420.0, telegram: false, hx: true, mode: 'demo',
      address: location.protocol === 'file:' ? '체험 모드 (파일로 열림)' : location.origin + location.pathname,
    };
    const t = nowSec();
    this.addEvent(1, t - 86400 * 2 - 3600, 1, 2);   // 이틀 전: 왼쪽, 꺼냈어요, 열쇠
    this.addEvent(2, t - 86400 - 7200, 4, 1);       // 어제: 오른쪽, 해결함, 동전
    this.addEvent(1, t - 5400, 2, 0);               // 오늘: 왼쪽, 금속 아님
    this.washes.unshift({ id: this.nextId++, t: t - 86400, up: 0, b: 1, course: 60, g: 2400, unc: 0, done: 1 });
    this.counts = { pass: 12, warn: 3, unconfirmed: 1 };
    setInterval(() => this.tick(), 100);
  }

  addEvent(side, t, status, item) {
    const e = { id: this.nextId++, t, up: 0, b: 1, side, status, item };
    this.events.unshift(e);
    if (this.events.length > 60) this.events.pop();
    return e;
  }
  find(id) { return this.events.find((e) => e.id === Number(id)); }
  go(s) { this.state = s; this.stateStart = Date.now(); }
  elapsed() { return Date.now() - this.stateStart; }
  openUnc() { return this.events.filter((e) => e.status === 3).length; }

  washStatus() {
    if (!this.wash) return { running: false, id: 0, course: this.settings.courseMin, elapsed: 0, remain: 0 };
    const el = Math.floor((Date.now() - this.wash.start) / 1000) + this.wash.skip;
    const total = this.wash.course * 60;
    return { running: true, id: this.wash.id, course: this.wash.course, elapsed: el, remain: Math.max(0, total - el) };
  }

  startWash(course, grams) {
    if (this.wash) this.endWash(2);
    const w = { id: this.nextId++, t: nowSec(), up: 0, b: 1, course, g: Math.round(grams), unc: this.openUnc(), done: 0 };
    this.washes.unshift(w);
    this.wash = { id: w.id, course, start: Date.now(), skip: 0 };
  }
  endWash(code) {
    if (!this.wash) return;
    const w = this.washes.find((x) => x.id === this.wash.id);
    if (w) w.done = code;
    this.wash = null;
  }

  tick() {
    const el = this.elapsed();
    if (this.state === 'scanning' && el >= 1500) {
      const side = this.pendingSide;
      this.foundL = !!(side & 1);
      this.foundR = !!(side & 2);
      if (side) {
        const e = this.addEvent(side, nowSec(), 0, 0);
        this.counts.warn++;
        this.warnId = e.id;
        this.weightAtWarn = this.weight;
        this.go('warning');
      } else {
        this.counts.pass++;
        this.go('passed');
      }
    } else if (this.state === 'passed' && el >= 2000) {
      this.weight += 150;                 // 통과한 옷이 투입구로 들어감
      this.go('idle');
    } else if (this.state === 'warning' && el >= 30000) {
      const e = this.find(this.warnId);
      if (e) e.status = 5;
      this.warnId = 0;
      this.go('idle');
    } else if (this.state === 'alert' && el >= 10000) {
      this.go('idle');
    }
    const ws = this.washStatus();
    if (ws.running && ws.remain <= 0) {
      this.endWash(1);
      toast('세탁이 끝났어요. 빨래를 널어 주세요.');
    }
  }

  // ---- 체험 버튼 ----
  demo(action) {
    if (action === 'clean' || action === 'left' || action === 'both') {
      if (this.state !== 'idle') return '지금 상태가 끝나면 다시 눌러 주세요';
      this.pendingSide = action === 'clean' ? 0 : action === 'left' ? 1 : 3;
      this.go('scanning');
      return null;
    }
    if (action === 'ignore') {
      if (this.state !== 'warning') return '먼저 금속이 있는 옷을 올려 주세요';
      const e = this.find(this.warnId);
      if (e) e.status = 3;
      this.counts.unconfirmed++;
      this.weight += 150;
      this.warnId = 0;
      this.alertByEmpty = false;
      this.go('alert');
      return null;
    }
    if (action === 'empty') {
      if (this.weight < 300) return '바구니에 빨래가 더 쌓여야 해요 (300g 이상)';
      if (!this.wash) this.startWash(this.settings.courseMin, this.weight);
      this.weight = 0;
      if (this.openUnc() > 0 && this.state !== 'warning') { this.alertByEmpty = true; this.go('alert'); }
      return null;
    }
    if (action === 'fast') {
      if (!this.wash) return '진행 중인 세탁이 없어요';
      this.wash.skip += 600;
      return null;
    }
    return null;
  }

  // ---- API와 같은 모양으로 답하기 ----
  status() {
    return {
      state: this.state, stateKo: STATE_KO[this.state],
      metalL: false, metalR: false, ir: this.state === 'scanning',
      foundL: this.foundL, foundR: this.foundR,
      warnId: this.state === 'warning' ? this.warnId : 0,
      alertByEmpty: this.state === 'alert' && this.alertByEmpty,
      hx: true, weight: Math.round(this.weight), fullG: this.settings.fullG,
      unconfirmed: this.openUnc(), counts: Object.assign({}, this.counts),
      muted: this.settings.muted, quiet: false, wash: this.washStatus(),
      net: { mode: 'demo', online: false, address: this.settings.address },
      time: nowSec(), up: Math.floor((Date.now() - this.bootAt) / 1000), boot: 1, telegram: false,
    };
  }
  history() {
    return { now: nowSec(), up: Math.floor((Date.now() - this.bootAt) / 1000), boot: 1,
      counts: Object.assign({}, this.counts),
      events: this.events.map((e) => Object.assign({}, e)),
      washes: this.washes.map((w) => Object.assign({}, w)) };
  }
  command(cmd, p) {
    const ok = (msg) => ({ ok: true, msg });
    const err = (msg) => ({ ok: false, msg });
    const id = Number(p.id || 0);
    switch (cmd) {
      case 'confirm':
        if (this.state !== 'warning') return err('지금은 경고 중이 아니에요');
        this.find(this.warnId).status = 1; this.warnId = 0; this.go('passed');
        return ok('꺼냈어요로 처리했어요');
      case 'falsealarm':
      case 'resolve': {
        if (cmd === 'falsealarm' && (id === 0 || id === this.warnId) && this.state === 'warning') {
          this.find(this.warnId).status = 2; this.warnId = 0; this.go('passed');
          return ok('금속이 아니었던 것으로 기록했어요');
        }
        const e = this.find(id);
        if (!e) return err('기록을 찾지 못했어요');
        if (e.status !== 3 && e.status !== 5) return err('이 기록은 바꿀 수 없어요');
        e.status = cmd === 'resolve' ? 4 : 2;
        if (this.state === 'alert' && this.openUnc() === 0) this.go('idle');
        return ok(cmd === 'resolve' ? '해결했어요' : '금속이 아니었던 것으로 기록했어요');
      }
      case 'resolveall': {
        let n = 0;
        this.events.forEach((e) => { if (e.status === 3) { e.status = 4; n++; } });
        if (this.state === 'alert') this.go('idle');
        return ok(`미확인 ${n}건을 해결했어요`);
      }
      case 'item': {
        const e = this.find(id);
        if (!e) return err('기록을 찾지 못했어요');
        e.item = Number(p.item) || 0;
        return ok();
      }
      case 'mute':
        this.settings.muted = !this.settings.muted;
        return ok(this.settings.muted ? '무음 모드를 켰어요' : '무음 모드를 껐어요');
      case 'test': return ok('점검 중이에요 (체험 모드라 기기는 없어요)');
      case 'tare': this.weight = 0; return ok('무게 0점을 맞췄어요');
      case 'calibrate':
        return Number(p.grams) >= 50 ? ok('보정을 마쳤어요 (체험)') : err('50g 이상의 무게를 입력해 주세요');
      case 'reset':
        this.events = []; this.washes = []; this.wash = null; this.warnId = 0;
        this.counts = { pass: 0, warn: 0, unconfirmed: 0 }; this.go('idle');
        return ok('기록과 횟수를 모두 지웠어요');
      default: return err('모르는 명령이에요');
    }
  }
  washCmd(action, p) {
    const course = Math.min(240, Math.max(10, Number(p.course) || this.settings.courseMin));
    if (action === 'start') { this.startWash(course, this.weight); return { ok: true, msg: '세탁을 시작했어요' }; }
    if (action === 'stop') { this.endWash(2); return { ok: true, msg: '세탁을 멈췄어요' }; }
    if (action === 'course') { if (this.wash) { this.wash.course = course; const w = this.washes.find((x) => x.id === this.wash.id); if (w) w.course = course; } return { ok: true, msg: '코스를 바꿨어요' }; }
    return { ok: false, msg: '모르는 동작이에요' };
  }
  saveSettings(obj) {
    const s = this.settings;
    Object.keys(obj).forEach((k) => {
      if (!(k in s)) return;
      const v = obj[k];
      s[k] = typeof s[k] === 'boolean' ? (v === true || v === '1' || v === 1) : Number(v);
    });
    return { ok: true, msg: '저장했어요' };
  }
}

let demoDevice = null;
const DemoApi = {
  status:       async () => demoDevice.status(),
  history:      async () => demoDevice.history(),
  settings:     async () => Object.assign({}, demoDevice.settings),
  saveSettings: async (obj) => demoDevice.saveSettings(obj),
  command:      async (cmd, params = {}) => demoDevice.command(cmd, params),
  wash:         async (action, params = {}) => demoDevice.washCmd(action, params),
};

// =====================================================================
//  3. 화면 상태
// =====================================================================
let api = RealApi;
let isDemo = false;
let S = null;            // 마지막 /api/status
let H = null;            // 마지막 /api/history
let ST = null;           // 마지막 /api/settings
let currentTab = 'home';
let filter = 'all';
let chosenCourse = null;
let sheetOpenKey = '';
let sheetDismissed = '';
let failCount = 0;
let lastSig = '';

// =====================================================================
//  4. 그리기
// =====================================================================
function pantsMark(L, R, color, size = 108) {
  const dot = (x, on) => on
    ? `<circle cx="${x}" cy="46" r="24" fill="none" stroke="${color}" stroke-width="2" opacity=".45"/><circle cx="${x}" cy="46" r="15" fill="${color}"/>`
    : '';
  return `<svg class="pants-mark" width="${size}" height="${Math.round(size * 1.1)}" viewBox="0 0 160 176" aria-hidden="true">
    <path d="M28 14h104l12 152h-50l-14-98-14 98H16z" fill="#F9F2E5"/>
    <path d="M28 14h104v14H28z" fill="#E7DDCB"/>
    <path d="M36 28q4 26 32 30M124 28q-4 26-32 30" stroke="#A8BCD2" stroke-width="3" fill="none" stroke-linecap="round"/>
    ${dot(52, L)}${dot(108, R)}</svg>`;
}

function renderStatus() {
  if (!S) return;
  const st = S.state;
  const side = sideKo(S.foundL, S.foundR);
  let title = '';
  let sub = '';
  switch (st) {
    case 'idle':     title = '지금은 대기 중이에요';        sub = '주머니가 있는 옷을 패드에 올려 주세요.'; break;
    case 'scanning': title = '주머니를 살펴보는 중이에요';  sub = '1.5초만 그대로 두세요.'; break;
    case 'passed':   title = '통과! 주머니가 깨끗해요';     sub = '이제 투입구로 넣어 주세요.'; break;
    case 'warning':  title = `${side} 주머니에 뭔가 있어요`; sub = '꺼낸 뒤 확인 버튼을 눌러 주세요.'; break;
    case 'alert':
      title = S.alertByEmpty ? '세탁 전에 확인할 옷이 있어요' : '확인 안 하고 바구니에 넣었어요';
      sub = '바구니에서 꺼내 주머니를 확인해 주세요.';
      break;
    default: title = st;
  }
  const card = $('statusCard');
  card.className = 'status-card st-' + st;
  const label = esc(S.stateKo || STATE_KO[st] || st);
  if (st === 'warning' || st === 'alert') {
    // B안: 바지 그림이 먼저 — 문제 있는 주머니를 색으로 표시
    const color = st === 'warning' ? '#F3D277' : '#F28B82';
    const known = S.foundL || S.foundR;
    let msg;
    if (st === 'warning') msg = `${side} 주머니에 금속이 있어요. 꺼낸 뒤 '꺼냈어요'를 눌러 주세요.`;
    else if (known) msg = `${side} 주머니에 금속이 남아 있어요. 바구니에서 꺼내 확인해 주세요.`;
    else msg = '바구니에서 꺼내 주머니를 확인해 주세요.';
    const btn = st === 'warning'
      ? '<button class="btn btn-main" data-action="confirm">꺼냈어요</button>'
      : '<button class="btn btn-main" data-action="resolveall">꺼내서 확인했어요</button>';
    setHTML(card, `
      <div class="st-visual">
        ${pantsMark(S.foundL, S.foundR, color)}
        <div><div class="status-label">${label}</div><div class="status-title">${esc(title)}</div></div>
      </div>
      <div class="status-sub">${esc(msg)}</div>
      <div class="st-actions">${btn}<button class="more-link" data-action="open-sheet">자세히 <span aria-hidden="true">›</span></button></div>`);
  } else {
    setHTML(card, `
      <div class="status-label">${label}</div>
      <div class="status-title">${esc(title)}</div>
      <div class="status-sub">${esc(sub)}</div>`);
  }

  // 미확인 배너
  const banner = $('banner');
  if (S.unconfirmed > 0) {
    banner.classList.remove('hidden');
    setHTML(banner, `<div class="b-label">세탁 전에</div>
      <div class="b-head">확인 안 된 옷 <em>${S.unconfirmed}벌</em></div>
      <div class="b-sub">세탁기에 넣기 전에 주머니를 확인해 주세요.</div>
      ${st === 'alert' ? '' : '<button class="btn btn-main" data-action="resolveall">확인했어요</button>'}`);
  } else {
    banner.classList.add('hidden');
  }

  // 세탁 중 미니 카드
  const mini = $('washMini');
  if (S.wash && S.wash.running) {
    mini.classList.remove('hidden');
    setHTML(mini, `<div class="row between" data-action="go" data-tab="wash" style="cursor:pointer">
      <div><b>세탁 중</b> <span class="muted small">· ${esc(courseName(S.wash.course))} ${S.wash.course}분</span></div>
      <span class="value-pill">${Math.ceil(S.wash.remain / 60)}분 남음</span></div>`);
  } else {
    mini.classList.add('hidden');
  }

  // 빨래량 게이지
  const w = Math.max(0, S.weight || 0);
  const full = S.fullG || 700;
  const pct = Math.min(100, (w / full) * 100);
  $('gaugeKg').textContent = (w / 1000).toFixed(1);
  $('gaugeMax').textContent = ` / ${(full / 1000).toFixed(1)}kg`;
  $('gauge').firstElementChild.style.width = pct + '%';
  $('gauge').classList.toggle('full', pct >= 100);
  let msg = '여유 있어요';
  if (!S.hx) msg = '로드셀 없음';
  else if (pct >= 100) msg = '<span class="hl">빨래할 때가 됐어요</span>';
  else if (pct >= 60) msg = '조금씩 차고 있어요';
  setHTML($('gaugeMsg'), msg);
  $('gaugeNote').textContent = S.hx
    ? '바구니를 비우면 세탁 시작으로 자동 기록돼요.'
    : '로드셀이 연결되지 않아 무게를 알 수 없어요.';

  // 빠른 조작, 숫자, 탭 배지
  const mute = $('btnMute');
  mute.textContent = S.muted ? '무음 해제' : '무음 모드';
  mute.className = 'btn ' + (S.muted ? 'btn-sub' : 'btn-ghost');
  $('cPass').textContent = S.counts.pass;
  $('cWarn').textContent = S.counts.warn;
  $('cUnc').textContent = S.counts.unconfirmed;
  const badge = $('logBadge');
  badge.textContent = S.unconfirmed;
  badge.classList.toggle('hidden', !(S.unconfirmed > 0));

  if (currentTab === 'wash') renderWash();
  updateSheet();
}

function timeLabel(t, up, b) {
  if (t > 0) {
    const d = new Date(t * 1000);
    const today = new Date();
    const yest = new Date(Date.now() - 86400000);
    const hm = `${String(d.getHours()).padStart(2, '0')}:${String(d.getMinutes()).padStart(2, '0')}`;
    if (d.toDateString() === today.toDateString()) return `오늘 ${hm}`;
    if (d.toDateString() === yest.toDateString()) return `어제 ${hm}`;
    return `${d.getMonth() + 1}/${d.getDate()} ${hm}`;
  }
  if (S && b === S.boot) {
    const ago = Math.max(0, (S.up || 0) - up);
    if (ago < 60) return '방금';
    if (ago < 3600) return `${Math.floor(ago / 60)}분 전`;
    return `${Math.floor(ago / 3600)}시간 전`;
  }
  return '이전에 켜졌을 때';
}

function renderLog() {
  if (!H) return;
  const weekly = H.now > 0;
  const evs = weekly ? H.events.filter((e) => e.t > 0 && e.t >= H.now - 7 * 86400) : H.events;
  const saved = evs.filter((e) => e.status === 1 || e.status === 4).length;
  const itemCount = {};
  H.events.forEach((e) => { if (e.item > 0) itemCount[e.item] = (itemCount[e.item] || 0) + 1; });
  const top = Object.keys(itemCount).sort((a, b) => itemCount[b] - itemCount[a])[0];
  const topText = top
    ? `구출한 물건 1위: <span class="hl">${esc(ITEMS[top])} ${itemCount[top]}개</span>`
    : '기록에서 나온 물건을 고르면 여기에 1위가 나와요.';
  setHTML($('weekCard'), `<h3>${weekly ? '이번 주' : '지금까지'}</h3>
    <div class="week">
      <div class="stat warn"><div class="num">${evs.length}</div><div class="lbl">금속 발견</div></div>
      <div class="stat pass"><div class="num">${saved}</div><div class="lbl">세탁기를 지킨 횟수</div></div>
    </div>
    <div class="muted small" style="margin-top:10px">${topText}</div>`);

  const show = H.events.filter((e) => {
    if (filter === 'todo') return e.status === 0 || e.status === 3 || e.status === 5;
    if (filter === 'done') return e.status === 1 || e.status === 4;
    if (filter === 'false') return e.status === 2;
    return true;
  });
  if (!show.length) {
    setHTML($('eventList'), `<div class="empty">${filter === 'all' ? '아직 기록이 없어요.<br>금속이 감지되면 여기에 쌓여요.' : '해당하는 기록이 없어요.'}</div>`);
    return;
  }
  const liveWarn = S && S.state === 'warning' ? S.warnId : 0;
  setHTML($('eventList'), show.map((e) => {
    const st = STATUS[e.status] || STATUS[0];
    const items = ITEMS.slice(1).map((n, i) =>
      `<button class="chip item ${e.item === i + 1 ? 'on' : ''}" data-action="item" data-id="${e.id}" data-item="${i + 1}">${n}</button>`).join('');
    let actions = '';
    if (e.status === 0 && e.id === liveWarn) {
      actions = `<div class="btn-row"><button class="btn btn-main btn-small" data-action="confirm">꺼냈어요</button>
        <button class="btn btn-ghost btn-small" data-action="falsealarm" data-id="${e.id}">괜찮아요</button></div>`;
    } else if (e.status === 3 || e.status === 5) {
      actions = `<div class="btn-row"><button class="btn btn-main btn-small" data-action="resolve" data-id="${e.id}">해결했어요</button>
        <button class="btn btn-ghost btn-small" data-action="falsealarm" data-id="${e.id}">금속 아니었어요</button></div>`;
    }
    const urgent = e.status === 0 || e.status === 3 || e.status === 5;
    return `<div class="event${urgent ? (e.status === 3 ? ' urgent u-alert' : ' urgent u-warn') : ''}">
      <div class="event-head">
        <div class="grow"><div class="event-title">${sideFromBits(e.side)} 주머니</div>
          <div class="muted small">${esc(timeLabel(e.t, e.up, e.b))}</div></div>
        <span class="badge ${st.cls}">${st.name}</span>
      </div>
      <div class="chips">${items}</div>
      ${actions}
    </div>`;
  }).join(''));
}

function renderWash() {
  if (!S) return;
  const unc = S.unconfirmed || 0;
  const check = $('checkCard');
  check.className = 'banner check-block';
  setHTML(check, unc
    ? `<div class="b-label">세탁 전에</div>
       <div class="b-head">확인 안 된 옷 <em>${unc}벌</em></div>
       <div class="b-sub">세탁기에 넣기 전에 주머니를 확인해 주세요.</div>
       <button class="btn btn-main" data-action="resolveall">확인했어요</button>`
    : `<div class="b-label">세탁 전에</div>
       <div class="b-head">안심 세탁 <em class="ok">OK</em></div>
       <div class="b-sub">확인 안 된 옷이 없어요.</div>`);

  const ws = S.wash || { running: false };
  const def = (ST && ST.courseMin) || ws.course || 60;
  if (chosenCourse === null) chosenCourse = def;
  const chips = (sel) => COURSES.map(([m, n]) =>
    `<button class="chip ${m === sel ? 'on' : ''}" data-action="course" data-course="${m}">${n} ${m}분</button>`).join('');

  if (ws.running) {
    const total = ws.course * 60;
    const p = total ? Math.min(1, ws.elapsed / total) : 0;
    const C = 2 * Math.PI * 44;
    const remainMin = Math.ceil(ws.remain / 60);
    setHTML($('washCard'), `
      <div class="row between"><h3>세탁 중</h3><span class="meta">${esc(courseName(ws.course))} ${ws.course}분</span></div>
      <div class="ring-wrap">
        <svg viewBox="0 0 100 100"><circle cx="50" cy="50" r="44" stroke="#1E3756" stroke-width="6" fill="none"/>
        <circle cx="50" cy="50" r="44" stroke="#F3D277" stroke-width="6" fill="none" stroke-linecap="round"
          stroke-dasharray="${C.toFixed(1)}" stroke-dashoffset="${(C * (1 - p)).toFixed(1)}"/></svg>
        <div class="ring-center"><div class="big-num">${remainMin}<small>분</small></div><div class="muted small">남았어요</div></div>
      </div>
      <div class="muted small" style="text-align:center;margin-bottom:6px">코스 바꾸기</div>
      <div class="chips" style="justify-content:center;margin-bottom:12px">${chips(ws.course)}</div>
      <button class="btn btn-ghost btn-block" data-action="wash-stop">세탁 멈추기</button>`);
  } else {
    setHTML($('washCard'), `
      <h3>세탁 시작</h3>
      <div class="muted small" style="margin-bottom:10px">바구니를 비우면 자동으로 시작이 기록돼요. 직접 시작하려면 코스를 고르세요.</div>
      <div class="chips" style="margin-bottom:12px">${chips(chosenCourse)}</div>
      <button class="btn btn-main btn-block" data-action="wash-start">세탁 시작</button>`);
  }

  if (!H) return;
  const list = H.washes.length
    ? H.washes.map((w) => {
        const state = w.done === 0 ? '<span class="badge b-open">진행 중</span>'
          : w.done === 1 ? '<span class="badge b-ok">끝남</span>' : '<span class="badge b-false">중지</span>';
        const unc = w.unc > 0 ? ` · <span style="color:#B4262B">미확인 ${w.unc}</span>` : '';
        return `<div class="wash-item"><div><div>${esc(timeLabel(w.t, w.up, w.b))}</div>
          <div class="muted small">${esc(courseName(w.course))} ${w.course}분 · ${(w.g / 1000).toFixed(1)}kg${unc}</div></div>${state}</div>`;
      }).join('')
    : '<div class="empty">아직 세탁 기록이 없어요.</div>';
  setHTML($('washList'), list);
}

function renderSettings() {
  if (!ST) return;
  const setIfIdle = (el, v) => { if (document.activeElement !== el) el.value = v; };
  setIfIdle($('sHold'), ST.metalHoldMs);
  setIfIdle($('sJump'), ST.weightJumpG);
  setIfIdle($('sFull'), ST.fullG);
  setIfIdle($('sCourse'), ST.courseMin);
  setIfIdle($('qFrom'), ST.quietFrom);
  setIfIdle($('qTo'), ST.quietTo);
  ['nWarn', 'nUnconf', 'nFull', 'nWash'].forEach((k) => { $(k).checked = !!ST[k]; });
  $('sMuted').checked = S ? !!S.muted : !!ST.muted;
  updatePills();

  let connV, connCls, connSub;
  if (ST.mode === 'sta') { connV = '연결됨'; connCls = 'ok'; connSub = '휴대폰 핫스팟으로 연결됐어요.'; }
  else if (ST.mode === 'ap') { connV = '연결됨'; connCls = 'ok'; connSub = "인터넷 없이 탈탈 Wi-Fi('TALTAL')에 바로 연결됐어요."; }
  else { connV = '체험 모드'; connCls = 'gray'; connSub = '실제 기기 없이 연습용 데이터로 보여 주고 있어요.'; }
  const calDone = !!ST.calFactor;
  setHTML($('setConn'), `
    <div class="kv"><span>기기 연결</span><b class="${connCls}">${connV}</b></div>
    <div class="kv-sub">${esc(connSub)}</div>
    <div class="kv"><span>금속 센서</span><b class="gray">초음파로 대신 (MVP)</b></div>
    <div class="kv-sub">센서 위 6cm 안에 물체가 오면 금속으로 가정해요. 실제 제품에서는 유도형 금속 센서가 들어가요.</div>
    <div class="kv"><span>무게 센서</span><b class="${ST.hx ? 'ok' : 'bad'}">${ST.hx ? '정상' : '연결 안 됨'}</b></div>
    ${ST.hx ? '' : '<div class="kv-sub">무게 센서 선이 빠졌는지 확인해 주세요.</div>'}
    <div class="kv"><span>무게 맞추기</span><b class="${calDone ? 'ok' : 'warn'}">${calDone ? '완료' : '아직 안 했어요'}</b></div>
    ${calDone ? '' : '<div class="kv-sub">아래 무게 맞추기를 한 번 해 주세요.</div>'}`);
  $('tgNote').textContent = ST.telegram
    ? '휴대폰 잠금 화면 알림(텔레그램)이 켜져 있어요. 아래에서 받을 알림을 고르세요.'
    : '잠금 화면 알림을 받으려면 secrets.h에서 텔레그램을 켜 주세요. 꺼져 있어도 이 앱 화면에는 모두 표시돼요.';
  $('shareAddr').textContent = ST.address || location.href;
}

function updatePills() {
  $('vHold').textContent = `${(Number($('sHold').value) / 1000).toFixed(2)}초`;
  $('vJump').textContent = `${$('sJump').value}g`;
  $('vFull').textContent = `${(Number($('sFull').value) / 1000).toFixed(1)}kg`;
}

// ---------- 경고 상세 시트 ----------
function pantsSVG(l, r, color) {
  const fill = (on) => (on ? color : '#DCE4E1');
  return `<svg viewBox="0 0 160 170" fill="none" aria-hidden="true">
    <path d="M30 10h100l12 150h-48l-14-95-14 95H18z" fill="#F9F2E5" stroke="#F9F2E5" stroke-width="3" stroke-linejoin="round"/>
    <path d="M38 12q4 26 30 30M122 12q-4 26-30 30" stroke="#A8BCD2" stroke-width="2.5" stroke-linecap="round"/>
    <circle cx="52" cy="34" r="11" fill="${fill(l)}"/>
    <circle cx="108" cy="34" r="11" fill="${fill(r)}"/>
  </svg>`;
}

function sheetKeyFor(s) {
  if (!s) return '';
  if (s.state === 'warning') return 'w' + s.warnId;
  if (s.state === 'alert') return 'a' + (s.alertByEmpty ? 'e' : '') + s.unconfirmed;
  return '';
}

function sheetPockets(s, cls) {
  return `<div class="pockets ${cls}">
    <div class="pocket ${s.foundL ? 'hit' : ''}"><span class="k">왼쪽 주머니</span><b>${s.foundL ? '금속 있음' : '깨끗함'}</b></div>
    <div class="pocket ${s.foundR ? 'hit' : ''}"><span class="k">오른쪽 주머니</span><b>${s.foundR ? '금속 있음' : '깨끗함'}</b></div>
  </div>`;
}

function renderSheet() {
  const s = S;
  const isWarn = s.state === 'warning';
  const label = $('sheetLabel');
  label.className = 'badge ' + (isWarn ? 'b-open' : 'b-unc');
  label.textContent = isWarn ? '경고' : '미확인';
  const showSides = isWarn || !s.alertByEmpty;
  setHTML($('sheetPants'), pantsMark(showSides && s.foundL, showSides && s.foundR, isWarn ? '#F3D277' : '#F28B82', 132));
  if (isWarn) {
    $('sheetTitle').textContent = `${sideKo(s.foundL, s.foundR)} 주머니에 뭔가 있어요`;
    $('sheetSub').textContent = "주머니에서 꺼낸 뒤 '꺼냈어요'를 눌러 주세요. 기기의 확인 버튼을 눌러도 돼요.";
    setHTML($('sheetActions'), `${sheetPockets(s, 'pw')}
      <button class="btn btn-main btn-block" data-action="confirm">꺼냈어요</button>
      <button class="btn btn-ghost btn-block" data-action="falsealarm" data-id="0">괜찮아요 · 지퍼나 단추였어요</button>`);
  } else {
    $('sheetTitle').textContent = s.alertByEmpty ? '세탁 전에 확인할 옷이 있어요' : '확인하지 않은 옷이 바구니에 들어갔어요';
    $('sheetSub').textContent = `확인 안 된 옷 ${s.unconfirmed}벌 · 바구니에서 꺼내 주머니를 확인해 주세요.`;
    setHTML($('sheetActions'), `${s.alertByEmpty ? '' : sheetPockets(s, 'pa')}
      <button class="btn btn-main btn-block" data-action="resolveall">꺼내서 확인했어요</button>
      <button class="btn btn-ghost btn-block" data-action="go" data-tab="log">기록 보기</button>`);
  }
}

function openSheet() {
  if (!S || !sheetKeyFor(S)) return;
  sheetOpenKey = sheetKeyFor(S);
  renderSheet();
  $('sheetBack').classList.remove('hidden');
}

function closeSheet(byUser) {
  if (byUser) sheetDismissed = sheetOpenKey;
  sheetOpenKey = '';
  $('sheetBack').classList.add('hidden');
}

function updateSheet() {
  const key = sheetKeyFor(S);
  if (!key) { if (sheetOpenKey) closeSheet(false); return; }
  if (sheetOpenKey) { sheetOpenKey = key; renderSheet(); return; }
  if (key !== sheetDismissed) openSheet();          // 새 경고가 오면 자동으로 열림
}

// ---------- 알림 토스트 ----------
let toastTimer = 0;
function toast(msg) {
  if (!msg) return;
  const t = $('toast');
  t.textContent = msg;
  t.classList.add('show');
  clearTimeout(toastTimer);
  toastTimer = setTimeout(() => t.classList.remove('show'), 2200);
}

function setConn(kind, text) {
  const c = $('conn');
  c.className = 'conn ' + kind;
  c.textContent = text;
}

// =====================================================================
//  5. 데이터 불러오기
// =====================================================================
async function pollStatus() {
  try {
    S = await api.status();
    failCount = 0;
    if (isDemo) setConn('demo', '체험 모드');
    else setConn('on', S.net && S.net.mode === 'ap' ? '기기 Wi-Fi' : '연결됨');
    renderStatus();
    const sig = [S.counts.pass, S.counts.warn, S.counts.unconfirmed, S.unconfirmed, S.warnId,
      S.state, S.wash && S.wash.running, S.wash && S.wash.course].join('|');
    if (sig !== lastSig) { lastSig = sig; pollHistory(); }
  } catch (e) {
    failCount++;
    if (failCount >= 3) setConn('off', '연결 끊김');
  }
}

async function pollHistory() {
  try {
    H = await api.history();
    renderLog();
    if (currentTab === 'wash') renderWash();
  } catch (e) { /* 다음 번에 다시 시도 */ }
}

async function loadSettings() {
  try {
    ST = await api.settings();
    renderSettings();
  } catch (e) { /* 연결 끊김 표시는 pollStatus가 담당 */ }
}

async function run(promise) {
  try {
    const r = await promise;
    toast(r && r.msg ? r.msg : (r && r.ok ? '완료했어요' : '처리하지 못했어요'));
  } catch (e) {
    toast('기기와 연결이 안 돼요');
  }
  await pollStatus();
  await pollHistory();
}

// =====================================================================
//  6. 버튼·탭 연결
// =====================================================================
function goTab(name) {
  if (!['home', 'log', 'wash', 'settings'].includes(name)) name = 'home';
  currentTab = name;
  ['home', 'log', 'wash', 'settings'].forEach((t) => $('tab-' + t).classList.toggle('hidden', t !== name));
  document.querySelectorAll('#tabbar button').forEach((b) => b.classList.toggle('on', b.dataset.tab === name));
  const h = '#' + (name === 'settings' ? 'setup' : name);   // '#settings'는 claude.ai가 쓰는 이름이라 피함
  if (location.hash !== h) history.replaceState(null, '', h);
  window.scrollTo(0, 0);
  if (name === 'log') { renderLog(); pollHistory(); }
  if (name === 'wash') { renderWash(); pollHistory(); }
  if (name === 'settings') loadSettings();
}

function handleAction(el) {
  const a = el.dataset.action;
  const id = el.dataset.id;
  switch (a) {
    case 'open-sheet': sheetDismissed = ''; openSheet(); break;
    // 처리한 경고는 같은 경고로 시트가 다시 열리지 않게 표시해 둠
    case 'confirm':    sheetDismissed = sheetKeyFor(S); closeSheet(false); run(api.command('confirm')); break;
    case 'falsealarm':
      if (!id || id === '0') { sheetDismissed = sheetKeyFor(S); closeSheet(false); }
      run(api.command('falsealarm', { id: id || 0 }));
      break;
    case 'resolve':    run(api.command('resolve', { id })); break;
    case 'resolveall': sheetDismissed = sheetKeyFor(S); closeSheet(false); run(api.command('resolveall')); break;
    case 'item': {
      const e = H && H.events.find((x) => String(x.id) === String(id));
      const item = e && String(e.item) === el.dataset.item ? 0 : el.dataset.item;   // 다시 누르면 해제
      run(api.command('item', { id, item }));
      break;
    }
    case 'course': {
      const m = Number(el.dataset.course);
      if (S && S.wash && S.wash.running) run(api.wash('course', { course: m }));
      else { chosenCourse = m; renderWash(); }
      break;
    }
    case 'wash-start': run(api.wash('start', { course: chosenCourse || 60 })); break;
    case 'wash-stop':
      if (ask('세탁 기록을 멈출까요?')) run(api.wash('stop'));
      break;
    case 'go': closeSheet(false); goTab(el.dataset.tab); break;
    default: break;
  }
}

function tabFromHash() {
  const k = (location.hash || '#home').slice(1);
  return k === 'setup' ? 'settings' : k;
}

// 확인 창: 체험 모드(미리보기 화면 등 확인 창이 막힌 곳)에서는 묻지 않고 진행
function ask(msg) {
  if (isDemo) return true;
  try { return window.confirm(msg); } catch (e) { return true; }
}

function copyText(text) {
  if (navigator.clipboard && window.isSecureContext) return navigator.clipboard.writeText(text);
  const ta = document.createElement('textarea');           // http 주소에서는 이 방법으로 복사
  ta.value = text;
  ta.style.position = 'fixed';
  ta.style.opacity = '0';
  document.body.appendChild(ta);
  ta.select();
  document.execCommand('copy');
  ta.remove();
  return Promise.resolve();
}

let saveTimer = 0;
function saveSoon(obj) {
  clearTimeout(saveTimer);
  saveTimer = setTimeout(async () => {
    try { const r = await api.saveSettings(obj); toast(r.msg || '저장했어요'); } catch (e) { toast('저장하지 못했어요'); }
    loadSettings();
  }, 350);
}

function bindUI() {
  // 탭
  document.querySelectorAll('#tabbar button').forEach((b) => b.addEventListener('click', () => goTab(b.dataset.tab)));
  window.addEventListener('hashchange', () => goTab(tabFromHash()));

  // 화면 안의 동적 버튼 (data-action)
  document.addEventListener('click', (ev) => {
    const el = ev.target.closest('[data-action]');
    if (el) handleAction(el);
  });

  // 기록 필터
  document.querySelectorAll('#filters .chip').forEach((c) => c.addEventListener('click', () => {
    filter = c.dataset.filter;
    document.querySelectorAll('#filters .chip').forEach((x) => x.classList.toggle('on', x === c));
    renderLog();
  }));

  // 홈 빠른 조작
  $('btnMute').addEventListener('click', () => run(api.command('mute')));
  $('btnTest').addEventListener('click', () => run(api.command('test')));

  // 시트
  $('sheetClose').addEventListener('click', () => closeSheet(true));
  $('sheetBack').addEventListener('click', (ev) => { if (ev.target === $('sheetBack')) closeSheet(true); });

  // 설정: 방해금지 시간 선택지
  ['qFrom', 'qTo'].forEach((id) => {
    const sel = $(id);
    sel.innerHTML = '<option value="-1">끔</option>' +
      Array.from({ length: 24 }, (_, h) => `<option value="${h}">${h}시</option>`).join('');
  });

  // 설정: 바꾸면 바로 저장
  ['sHold', 'sJump', 'sFull'].forEach((id) => $(id).addEventListener('input', updatePills));
  $('sHold').addEventListener('change', () => saveSoon({ metalHoldMs: $('sHold').value }));
  $('sJump').addEventListener('change', () => saveSoon({ weightJumpG: $('sJump').value }));
  $('sFull').addEventListener('change', () => saveSoon({ fullG: $('sFull').value }));
  $('sCourse').addEventListener('change', () => { chosenCourse = Number($('sCourse').value); saveSoon({ courseMin: $('sCourse').value }); });
  ['nWarn', 'nUnconf', 'nFull', 'nWash'].forEach((k) =>
    $(k).addEventListener('change', () => saveSoon({ [k]: $(k).checked ? 1 : 0 })));
  $('qFrom').addEventListener('change', () => saveSoon({ quietFrom: $('qFrom').value, quietTo: $('qTo').value }));
  $('qTo').addEventListener('change', () => saveSoon({ quietFrom: $('qFrom').value, quietTo: $('qTo').value }));
  $('sMuted').addEventListener('change', () => {
    if (S && $('sMuted').checked !== !!S.muted) run(api.command('mute'));
  });

  // 설정: 기기
  $('btnTare').addEventListener('click', () => run(api.command('tare')));
  $('btnCal').addEventListener('click', () => {
    const g = Number($('calGrams').value);
    if (!(g >= 50)) { toast('50g 이상의 무게를 입력해 주세요'); return; }
    run(api.command('calibrate', { grams: g })).then(loadSettings);
  });
  $('btnCopy').addEventListener('click', () => {
    copyText($('shareAddr').textContent).then(() => toast('주소를 복사했어요'), () => toast('복사하지 못했어요'));
  });
  $('btnReset').addEventListener('click', () => {
    if (ask('감지 기록, 세탁 기록, 누적 횟수를 모두 지울까요?\n되돌릴 수 없어요.')) run(api.command('reset'));
  });

  // 체험 모드 버튼
  document.querySelectorAll('[data-demo]').forEach((b) => b.addEventListener('click', () => {
    if (!demoDevice) return;
    const msg = demoDevice.demo(b.dataset.demo);
    if (msg) toast(msg);
    pollStatus();
  }));
}

function startDemo() {
  isDemo = true;
  demoDevice = new DemoDevice();
  api = DemoApi;
  $('demoBar').classList.remove('hidden');
  setConn('demo', '체험 모드');
}

// =====================================================================
//  7. 시작
// =====================================================================
async function init() {
  bindUI();
  const params = new URLSearchParams(location.search);
  const wantDemo = location.protocol === 'file:' || params.has('demo');
  if (wantDemo) {
    startDemo();
  } else {
    try {
      const s = await RealApi.status();
      if (!s || !s.state) throw new Error('not taltal');
      S = s;
    } catch (e) {
      startDemo();                     // ESP32가 아닌 곳(Live Server 등)에서 열림
    }
  }
  await pollStatus();
  await pollHistory();
  loadSettings();
  goTab(tabFromHash());
  setInterval(pollStatus, 1000);
  setInterval(pollHistory, 5000);
}

document.addEventListener('DOMContentLoaded', init);
