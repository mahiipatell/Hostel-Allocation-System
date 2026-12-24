/* Draws the screens and passes every action to the C engine.
   No allocation rules live here: the engine decides what is allowed. */

const BRANCHES = ['Computer', 'Mechanical', 'Electrical'];
const BEDS = 3;
const SAVE_KEY = 'hostel-allocation';
const ICONS = {
  check: '<path d="M20 6 9 17l-5-5"/>', search: '<path d="m21 21-4.34-4.34"/><circle cx="11" cy="11" r="8"/>',
  undo: '<path d="M9 14 4 9l5-5"/><path d="M4 9h10.5a5.5 5.5 0 0 1 0 11H11"/>',
  download: '<path d="M12 15V3"/><path d="M21 15v4a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2v-4"/><path d="m7 10 5 5 5-5"/>',
  swap: '<path d="M8 3 4 7l4 4"/><path d="M4 7h16"/><path d="m16 21 4-4-4-4"/><path d="M20 17H4"/>',
  alert: '<path d="M12 7v6"/><path d="M12 17h.01"/>',
};

const app = document.getElementById('app');
const dialog = document.getElementById('dialog');
let engine;
let state = null;            // latest answer from the engine
let csv = '';                // the student list, kept so a session can be reopened
let isSample = false;
let roster = { count: 0, problems: [] };
const firstSetup = () => ({ floors: 2, rooms: 12, seats: [28, 12, 20], reserved: [6, 3, 4], hours: 24 });
let setup = firstSetup();
let shortlists = {};          // MIS number -> up to 3 rooms, saved by students before their turn
let fresh = false;            // true while the start screen shows a demo nobody has touched yet
let saved = true;
const SHORTLIST = 3;
const ui = { view: 'start', step: 3, student: 0, room: 0, picked: [], floor: 1, search: '', mis: '', tries: 3, problem: '', message: null, moving: false };

/* ---------- small helpers ---------- */

const esc = (s) => String(s).replace(/[&<>"']/g, (c) => `&#${c.charCodeAt(0)};`);
const icon = (name) => `<svg class="icon" viewBox="0 0 24 24" aria-hidden="true">${ICONS[name]}</svg>`;
const plural = (n, one, many = one + 's') => `${n} ${n === 1 ? one : many}`;
const nth = (n) => n + (n % 100 > 10 && n % 100 < 14 ? 'th' : ['th', 'st', 'nd', 'rd'][n % 10] || 'th');
const student = (id) => state.students[id - 1];           // merit numbers run 1, 2, 3...
const first = (s) => esc(s.name.split(' ')[0]);
const about = (s) => `${BRANCHES[s.branch]}, ${nth(s.id)}`;
const count = (status) => state.students.filter((s) => s.status === STATUS[status]).length;
const livingIn = (room) => state.students.filter((s) => s.room === room);
const heldIn = (room) => state.holds.filter((h) => h.room === room);
const freeBeds = (room) => BEDS - livingIn(room).length - heldIn(room).length;
const timeLeft = (hold) => {
  if (!hold.expires) return 'No time limit';
  const minutes = Math.max(1, Math.round((hold.expires - Date.now() / 1000) / 60));
  return minutes < 60 ? plural(minutes, 'minute') + ' left' : plural(Math.round(minutes / 60), 'hour') + ' left';
};
// data-do names the handler in `on`; the id lets focus survive a redraw
const button = (text, action, { value = '', main = false, disabled = false, wide = false, pic = '', id = `${action}-${value}` } = {}) =>
  `<button type="button" id="${id}" class="button${main ? ' main' : ''}${wide ? ' full-width' : ''}" data-do="${action}" data-value="${value}"${disabled ? ' disabled' : ''}>${pic && icon(pic)}${text}</button>`;
const link = (text, action, value = '') => `<button type="button" id="${action}-${value}" class="link" data-do="${action}" data-value="${value}">${text}</button>`;
const smallLink = (...args) => link(...args).replace('class="link"', 'class="link small"');
const header = (right, role = '') => `<header class="top"><button type="button" id="start" class="brand" data-do="intro">Hostel allocation</button><div class="row">${right}</div></header>${role}`;
// Says whose screen this is, on every screen. One person plays both parts in the demo.
const roleBar = (who, switchTo) => `<div class="role"><span>${who}</span>${switchTo}</div>`;
const asAdmin = () => roleBar('You’re the <b>admin</b>, the hostel office', state.next ? smallLink('Switch to student', 'beStudent') : '');
const asStudent = (s) => roleBar(s ? `You’re <b>${first(s)}</b>, ranked ${nth(s.id)}` : 'You’re <b>a student</b>', smallLink('Switch to admin', 'dashboard'));
const ahead = (s) => state.students.filter((x) => x.id < s.id && x.status === STATUS.pending).length + (state.next && student(state.next).status === STATUS.waiting ? 1 : 0);
const shortlist = (s) => (shortlists[s.mis] || []).filter((no) => Math.floor(no / 100) <= state.floors && no % 100 <= state.rooms);
const title = (text) => `<h1 tabindex="-1">${text}</h1>`;
const message = () => ui.message ? `<div class="message${ui.message.bad ? ' bad' : ''}"><span class="done${ui.message.bad ? ' bad' : ''}">${icon(ui.message.bad ? 'alert' : 'check')}</span><span>${ui.message.text}</span></div>` : '';

/* ---------- floor plan, shared by every screen that shows rooms ---------- */

function plan({ floors, rooms }, look, legend, clickable) {
  const half = Math.ceil(rooms / 2);
  const tile = (no) => {
    const r = look(no);
    const body = `<span class="head"><span class="no">${no}</span><span class="tag">${r.tag}</span></span><span class="beds">${[...r.beds].map((b) => `<span class="bed ${b}"></span>`).join('')}</span>`;
    return clickable
      ? `<button type="button" id="room-${no}" class="room ${r.look}" data-do="room" data-value="${no}" aria-pressed="${r.look === 'selected'}" aria-label="Room ${no}, ${esc(r.say || r.tag)}"${r.off ? ' disabled' : ''}>${body}</button>`
      : `<div class="room ${r.look}">${body}</div>`;
  };
  const shown = Math.min(ui.floor, floors);
  let html = `<div class="plan${half > 7 ? ' dense' : ''}" style="--n:${half}">`;
  if (floors > 1) html += `<div class="tabs">${Array.from({ length: floors }, (_, i) => `<button type="button" id="floor-${i + 1}" data-do="floor" data-value="${i + 1}" aria-pressed="${i + 1 === shown}">${floors < 4 ? 'Floor ' : ''}${i + 1}</button>`).join('')}</div>`;
  const key = `<div class="legend">${legend.map(([b, t]) => `<span><span class="bed ${b}"></span>${t}</span>`).join('')}</div>`;
  for (let f = 1; f <= floors; f++) {
    const side = (from, to) => { let s = ''; for (let r = from; r <= to; r++) s += tile(f * 100 + r); return `<div class="side">${s}</div>`; };
    html += `<section class="floor${f === shown ? ' shown' : ''}" aria-label="Floor ${f}"><div class="floor-top"><h2 class="floor-name">Floor ${f}</h2>${f === 1 ? key : `<div class="only-phone">${key}</div>`}</div>
      <div class="scroll"><div class="rooms">${side(1, half)}<div class="corridor">Corridor</div>${side(half + 1, rooms)}</div></div></section>`;
  }
  return html + '</div>';
}
const freeTag = (n) => `${n} free`;

/* ---------- screens ---------- */

const screens = {};

screens.start = () => `${header('')}<main><section class="panel">
    <div class="stack wide">${title('Fair hostel rooms, one student at a time')}<p class="soft">Students are ranked within their own branch. In that order, each one picks a room on the floor plan and invites roommates.</p></div>
    <div class="stack" style="gap:12px">${fresh || state.next ? button(fresh ? 'Try as a student' : 'Continue as a student', 'beStudent', { main: true, wide: true }) : ''}
      <p class="small soft">${state.next ? `It’s ${first(student(state.next))}’s turn. Pick a room and invite a friend.` : 'Every student in this session has been called.'}</p>
      ${button(fresh ? 'Try as the admin' : 'Continue as the admin', 'dashboard', { wide: true })}
      <p class="small soft">Run the hostel office: call students, swap rooms and watch seats fill.</p></div>
    <div class="stack" style="gap:0">${state.next ? link('See the wait before your turn', 'peek') : ''}${fresh ? '' : link('Start a fresh demo', 'askDemo')}${link('Set up my own hostel', 'own')}</div>
    ${isSample ? '<p class="small soft">All students here are made up.</p>' : ''}</section>
    <section class="view">${plan(state, adminRoom, [['t', 'Taken'], ['h', 'Held for a roommate'], ['f', 'Free']], false)}</section></main>`;

screens.queue = () => {
  const me = student(ui.student), before = ahead(me), mine = shortlist(me);
  const look = (no) => {
    const free = freeBeds(no), saved = mine.includes(no);
    return { off: !saved && (!free || mine.length === SHORTLIST), look: saved ? 'selected' : free ? '' : 'none', tag: saved ? 'Saved' : free ? freeTag(free) : 'Full', say: `${saved ? 'on your shortlist, ' : ''}${free ? freeTag(free) : 'full'}`, beds: ('t'.repeat(BEDS - free) + 'fff').slice(0, BEDS) };
  };
  return `${header('', asStudent(me))}<main><section class="panel"><div class="mine sky"><div><div>${before === 1 ? 'Person' : 'People'} ahead of you</div><div class="big">${before}</div></div></div>
    <div class="stack">${title(before ? `Not long now, ${first(me)}` : `You’re next, ${first(me)}`)}<p class="soft">While you wait, save up to ${SHORTLIST} rooms you like. They’ll be ready when you’re called.</p></div>
    <div class="stack only-wide"><h2>Your shortlist, ${mine.length} of ${SHORTLIST}</h2>${mine.length ? `<div class="card list">${mine.map((no) => `<div class="between"><div><div class="strong">Room ${no}</div><div class="small soft">${freeBeds(no) ? freeTag(freeBeds(no)) : 'Full now'}</div></div>${smallLink('Remove', 'save', no)}</div>`).join('')}</div>` : '<p class="soft">Select a room on the plan to save it.</p>'}
    <p class="small soft">Saving a room doesn’t hold it. Someone ahead of you can still take it.</p></div></section>
    <section class="view">${plan(state, look, [['t', 'Taken'], ['f', 'Free']], true)}</section>
    <div class="dock only-phone"><div class="strong">${mine.length ? `Saved: ${mine.join(', ')}` : 'Tap a room to save it'}</div><div class="small soft">${mine.length} of ${SHORTLIST}. Saving doesn’t hold a room.</div></div></main>`;
};

function setupProblems() {
  const bad = setup.seats.map((s, i) => (setup.reserved[i] > s ? `${BRANCHES[i]} has ${plural(s, 'seat')}, so reserved can be ${s} at most.` : ''));
  return { bad, general: bad.some(Boolean) ? '' : engine.check(setup) };
}

screens.setup = () => {
  const beds = setup.floors * setup.rooms * BEDS;
  const seats = setup.seats.reduce((a, b) => a + b, 0);
  const { bad, general } = setupProblems();
  const skipped = roster.problems.length;
  const steps = [
    ['Student list', roster.count ? `${plural(roster.count, 'student')}${isSample ? ' in the sample list' : ''}${skipped ? `, ${plural(skipped, 'row')} skipped` : ''}` : 'No students yet', roster.count > 0, () => `
      <p class="small soft">A CSV file with one student per line: serial, name, MIS, branch, category, CGPA.</p>
      ${skipped ? `<details><summary>Why ${plural(skipped, 'row was', 'rows were')} skipped</summary><ul class="problems small">${roster.problems.map((p) => `<li>Line ${p.line}: ${esc(p.why)}</li>`).join('')}</ul></details>` : ''}
      ${ui.problem ? `<p class="error">${esc(ui.problem)}</p>` : ''}
      <div class="row"><label class="button file">Choose a CSV file<input type="file" id="csv" accept=".csv,text/csv,text/plain"></label>${isSample ? '' : button('Use the sample list', 'sample')}</div>`],
    ['Building', `${plural(setup.floors, 'floor')}, ${plural(setup.rooms, 'room')} on each, ${beds} beds`, true, () => `
      ${[['Floors', 'floors', setup.floors], ['Rooms on each floor', 'rooms', setup.rooms]].map(([t, k, v]) => `<div class="between"><span>${t}</span><div class="stepper" role="group" aria-label="${t}"><button type="button" id="less-${k}" data-do="less" data-value="${k}" aria-label="Fewer">−</button><output>${v}</output><button type="button" id="more-${k}" data-do="more" data-value="${k}" aria-label="More">+</button></div></div>`).join('')}
      <p class="small soft">Every room has 3 beds, so that’s ${beds} beds.</p>`],
    ['Seats for each branch', `${seats} seats for ${beds} beds`, !general && !bad.some(Boolean), () => `
      <div class="seats"><span class="small soft">Branch</span><span class="small soft">Total</span><span class="small soft">Reserved</span>
      ${BRANCHES.map((b, i) => `<span>${b}</span>${['seats', 'reserved'].map((k) => `<input class="input${k === 'reserved' && bad[i] ? ' bad' : ''}" id="${k}-${i}" data-field="${k}" data-value="${i}" inputmode="numeric" maxlength="3" aria-label="${b}, ${k === 'seats' ? 'total seats' : 'reserved seats'}" value="${setup[k][i]}">`).join('')}${bad[i] ? `<span class="error">${bad[i]}</span>` : ''}`).join('')}</div>
      ${general ? `<p class="error">${esc(general)}</p>` : ''}`],
  ];
  const list = steps.map(([name, sum, ok, body], i) => (ui.step === i + 1
    ? `<div class="card active stack wide"><div><h2>${name}</h2><p class="small soft">${sum}</p></div>${body()}</div>`
    : `<div class="card step"><span class="done${ok ? '' : ' bad'}">${icon(ok ? 'check' : 'alert')}</span><div><div class="strong">${name}</div><div class="small soft">${sum}</div></div>${smallLink('Edit', 'step', i + 1)}</div>`)).join('');
  const ready = roster.count > 0 && !general && !bad.some(Boolean);
  return `${header('', roleBar('You’re the <b>admin</b>, the hostel office', ''))}<main><section class="panel">${title('Set up the hostel')}<div class="stack">${list}</div>
    ${button('Start allocation', 'start', { main: true, wide: true, disabled: !ready })}</section>
    <section class="view">${plan(setup, () => ({ look: '', tag: '3 free', beds: 'fff' }), [['f', 'Free bed']], false)}</section></main>`;
};

function adminRoom(no) {
  const living = livingIn(no), held = heldIn(no), free = freeBeds(no);
  const selected = ui.picked.includes(no);
  const names = living.map((s) => s.name).join(', ');
  const tag = free ? freeTag(free) : held.length ? 'Held' : 'Full';
  return { look: selected ? 'selected' : free ? '' : 'none', tag: selected ? 'Selected' : tag, say: `${tag}${names && `. ${names}`}`, beds: 't'.repeat(living.length) + 'h'.repeat(held.length) + 'f'.repeat(free) };
}

function nextCard(calm) {
  const next = state.next && student(state.next);
  const soon = state.students.filter((s) => s.status === STATUS.pending && s.id !== state.next).slice(0, 3);
  if (next) {
    return `<div class="card active stack wide"><div><div class="small soft">${next.status === STATUS.waiting ? 'From the waiting list' : 'Next in line'}</div><div class="name">${esc(next.name)}</div><div class="soft">${about(next)}</div></div><div class="row nowrap">${button(`Call ${first(next)}`, 'call', { value: next.id, main: !calm, wide: true })}${button('Not here', 'skip', { value: next.id })}</div>
      ${soon.length ? `<div><div class="small soft">Coming up</div>${soon.map((s) => `<div class="between"><span>${esc(s.name)} <span class="soft">${nth(s.id)}</span></span>${smallLink('See their screen', 'peek', s.id)}</div>`).join('')}</div>` : ''}</div>`;
  }
  if (state.waiting.length && !state.finalRound) {
    return `<div class="card active stack wide"><div><h2>Everyone has been called</h2><p class="soft">${plural(state.waiting.length, 'student is', 'students are')} still waiting. The final round lets them use seats left over in other branches. Reserved seats stay with reserved students.</p></div>${button('Open the final round', 'finalRound', { main: !calm, wide: true })}</div>`;
  }
  return `<div class="card active stack wide"><div><h2>Allocation complete</h2><p class="soft">${state.waiting.length ? `No seats are left that can go to the ${plural(state.waiting.length, 'student')} still waiting.` : 'Everyone who wanted a room has been called.'}</p></div>${button('Export the room list', 'export', { value: 'card', main: !calm, wide: true, pic: 'download' })}</div>`;
}

function pickedCard() {
  const [a, b] = ui.picked;
  if (b) {
    return `<div class="card active picked between" style="flex-wrap:wrap"><div><div class="strong">Swap rooms ${a} and ${b}?</div><div class="small soft">Everyone in both rooms moves, with the beds they’re holding.</div></div><div class="row">${button('Cancel', 'unpick')}${button('Swap rooms', 'swap', { main: true, pic: 'swap' })}</div></div>`;
  }
  const living = livingIn(a);
  return `<div class="card active picked stack wide"><div class="between"><h2>Room ${a}</h2>${smallLink('Close', 'unpick')}</div>
    <div class="people">${living.map((s) => `<div><span class="bed t"></span><div><div class="strong">${esc(s.name)}</div><div class="small soft">${about(s)}</div></div>${smallLink('Remove', 'cancel', s.id)}</div>`).join('')}
    ${heldIn(a).map((h) => `<div><span class="bed h"></span><div><div class="strong">${esc(student(h.id).name)}</div><div class="small soft">Invited by ${esc(student(h.by).name)}, ${timeLeft(h).toLowerCase()}</div></div></div>`).join('')}
    ${living.length ? '' : '<div>Nobody lives here yet.</div>'}</div><p class="small soft">To swap, select another room on the plan.</p></div>`;
}

screens.dashboard = () => {
  const total = state.students.length, have = count('allocated'), calling = count('pending'), no = count('declined'), skipped = count('skipped');
  const parts = [[have, '#afa1db'], [state.waiting.length, '#f0afa5'], [no + skipped, '#a9cbe8'], [calling, 'rgba(255,255,255,.8)']];
  const again = state.students.filter((s) => s.status === STATUS.skipped || s.status === STATUS.declined);
  const calm = ui.picked.length === 2;
  return `${header(`${button('Undo', 'undo', { pic: 'undo', disabled: !state.undo })}<span class="only-wide">${button('Export', 'export', { pic: 'download' })}</span>`, asAdmin())}
  <main><section class="panel"><div class="only-phone">${message()}</div><div class="stack wide">${title(`${have} of ${total} have a room`)}<div class="progress" aria-hidden="true">${parts.filter((p) => p[0]).map(([n, c]) => `<i style="flex:${n};background:${c}"></i>`).join('')}</div>
    <p class="soft">${calling} to call, ${state.waiting.length} waiting, ${no} said no${skipped ? `, ${skipped} skipped` : ''}</p></div>
    ${nextCard(calm)}
    <div class="stack wide"><h2>Open seats taken</h2>${BRANCHES.map((b, i) => {
      const open = state.seats[i] - state.reserved[i], t = state.taken[i * 2], r = state.taken[i * 2 + 1];
      return `<div class="stack" style="gap:6px"><div class="between"><span>${b}</span><span class="strong">${open && t === open ? `All ${open} taken` : `${t} of ${open}`}</span></div><div class="bar"><i style="width:${open ? (t / open) * 100 : 0}%"></i></div>${r ? `<span class="small soft">and ${r} of ${state.reserved[i]} reserved</span>` : ''}</div>`;
    }).join('')}</div>
    ${state.waiting.length ? `<div class="stack"><h2>Waiting for a seat</h2>${state.waiting.map((id, i) => `<div>${i + 1}. ${esc(student(id).name)} <span class="soft">${BRANCHES[student(id).branch]}</span></div>`).join('')}</div>` : ''}
    ${again.length ? `<details><summary>${plural(again.length, 'student')} skipped or said no</summary><div class="card list">${again.map((s) => `<div class="between"><div><div class="strong">${esc(s.name)}</div><div class="small soft">${s.status === STATUS.skipped ? 'Skipped' : 'Said no or gave up a room'}</div></div>${smallLink('Call again', 'recall', s.id)}</div>`).join('')}</div></details>` : ''}
    <div class="stack" style="gap:0">${state.next ? link('Fill the next 10 places for me (demo)', 'autofill') : ''}${link('Look up a student’s room', 'lookup')}<span class="only-phone">${link('Export the room list', 'export', 'phone')}</span>${link('Start over', 'askReset')}</div>
  </section><section class="view">${ui.picked.length ? pickedCard() : `<div class="only-wide">${message()}</div>`}
    ${plan(state, adminRoom, [['t', 'Taken'], ['h', 'Held for a roommate'], ['f', 'Free']], true)}
    <p class="small soft">Select a room to see who lives there. Select two to swap them.</p></section></main>`;
};

function misForm(text, action) {
  const sample = isSample && action === 'confirm' ? student(ui.student).mis : '';
  return `<form class="stack wide" data-submit="${action}"><div class="stack"><label for="mis" class="strong">MIS number</label>
    <input id="mis" class="input${ui.problem ? ' bad' : ''}" data-field="mis" inputmode="numeric" autocomplete="off" maxlength="20" value="${esc(ui.mis)}"${ui.problem ? ' aria-invalid="true" aria-describedby="mis-problem"' : ''}>
    ${ui.problem ? `<span class="error" id="mis-problem">${ui.problem}</span>` : ''}</div>
    <button type="submit" id="mis-go" class="button main">${text}</button></form>
    ${sample ? `<p class="small soft">This is a made-up student. ${smallLink(`Fill in ${sample}`, 'fillMis')}</p>` : ''}`;
}

screens.confirm = () => `${header('', asStudent(student(ui.student)))}<main class="single"><div class="stack">${title(`Hello, ${first(student(ui.student))}`)}<p class="soft">The hostel office has called you. Enter your MIS number to choose your room.</p></div>${misForm('Continue', 'confirm')}</main>`;

screens.lookup = () => `${header('', asStudent())}<main class="single"><div class="stack">${title('Find your room')}<p class="soft">Enter your MIS number to see your room or your place in line.</p></div>${misForm('Find my room', 'find')}</main>`;

function studentRoom(me) {
  return (no) => {
    const mine = heldIn(no).find((h) => h.id === me.id);
    const others = BEDS - freeBeds(no) - (mine ? 1 : 0);
    const free = BEDS - others;
    const can = me.room !== no && engine.canTake(me.id, no);
    const selected = ui.room === no;
    const lastBed = can && !free;                      // only held beds are left in the hostel
    const taken = lastBed ? BEDS - 1 : others;
    const y = selected || mine || me.room === no;
    const tag = selected ? 'Selected' : me.room === no ? 'Yours' : mine ? 'Invited' : lastBed ? freeTag(1) : free ? freeTag(free) : 'Full';
    const t = me.room === no ? taken - 1 : taken;
    return { off: !can, tag, look: selected ? 'selected' : mine ? 'invited' : can ? '' : 'none', say: `${tag}${taken && !selected ? `, ${plural(taken, 'bed')} taken` : ''}`, beds: ('t'.repeat(t) + (y ? 'y' : '') + 'fff').slice(0, BEDS) };
  };
}

screens.choose = () => {
  const me = student(ui.student);
  const invites = state.holds.filter((h) => h.id === me.id);
  const liked = ui.moving ? [] : shortlist(me);
  const go = button(ui.room ? `Take room ${ui.room}` : 'Pick a room first', 'take', { main: true, wide: true, disabled: !ui.room, id: 'take' });
  return `${header('', asStudent(me))}<main><section class="panel">
    <div class="stack">${title(ui.moving ? 'Choose a different room' : `Choose your room, ${first(me)}`)}<p class="soft">${ui.moving ? `You keep room ${me.room} until you take another one. Your invitations to roommates will be withdrawn.` : invites.length ? 'Accept an invitation, or pick any room with a free bed.' : 'Pick any room with a free bed.'}</p>
      <details><summary>How was I ranked?</summary><p class="small soft">You’re ${nth(me.id)} of ${state.students.length}. Your CGPA is ${me.cgpa.toFixed(2)} and the ${BRANCHES[me.branch]} average is ${me.average.toFixed(2)}. Everyone is compared with their own branch, so stricter marking in one branch doesn’t hold anyone back.</p></details></div>
    ${message()}
    ${invites.length ? `<div class="stack" style="gap:12px"><h2>Invited to</h2>${invites.map((h) => `<button type="button" id="invite-${h.room}" class="invitation" data-do="room" data-value="${h.room}" aria-pressed="${ui.room === h.room}"><span><span class="name" style="font-size:20px;line-height:26px">Room ${h.room}</span><span class="soft">with ${esc(student(h.by).name)}</span></span><span class="small soft">${timeLeft(h)}</span></button>`).join('')}</div>` : ''}
    ${liked.length ? `<div class="stack" style="gap:12px"><h2>Your shortlist</h2>${liked.map((no) => { const ok = engine.canTake(me.id, no); return `<button type="button" id="liked-${no}" class="invitation plain" data-do="room" data-value="${no}" aria-pressed="${ui.room === no}"${ok ? '' : ' disabled'}><span class="strong">Room ${no}</span><span class="small soft">${ok ? freeTag(Math.max(1, freeBeds(no))) : 'Full now'}</span></button>`; }).join('')}</div>` : ''}
    <div class="stack only-wide" style="gap:14px"><div style="display:grid">${go}</div>${ui.moving ? link('Keep my room', 'home') : link('I don’t need a room', 'decline')}</div></section>
    <section class="view">${plan(state, studentRoom(me), [['y', 'For you'], ['t', 'Taken'], ['f', 'Free']], true)}<div class="only-phone">${ui.moving ? link('Keep my room', 'home', 'phone') : link('I don’t need a room', 'decline', 'phone')}</div></section>
    <div class="dock only-phone">${go.replace('id="take"', 'id="take-phone"')}</div></main>`;
};

function myRoom(me, removable) {
  const f = freeBeds(me.room);
  const row = (bed, name, note, extra = '') => `<div><span class="bed ${bed}"></span><div><div class="strong">${name}</div>${note ? `<div class="small soft">${note}</div>` : ''}</div>${extra}</div>`;
  return `<div class="mine"><div><div>Your room, floor ${Math.floor(me.room / 100)}</div><div class="big">${me.room}</div></div><div class="people">
    ${row('y', 'You', '')}${livingIn(me.room).filter((s) => s.id !== me.id).map((s) => row('t', esc(s.name), BRANCHES[s.branch])).join('')}
    ${heldIn(me.room).map((h) => row('h', esc(student(h.id).name), h.by === me.id ? `Invited, ${timeLeft(h).toLowerCase()} to reply` : `Invited by ${esc(student(h.by).name)}`, removable && h.by === me.id ? smallLink('Remove', 'uninvite', h.id) : '')).join('')}
    ${f ? row('f', plural(f, 'free bed'), '') : ''}</div></div>`;
}

const canInvite = (me) => freeBeds(me.room) > 0 && state.holds.filter((h) => h.by === me.id).length < 2 && state.students.some((s) => s.id > me.id && s.status === STATUS.pending);

function results(me) {
  const q = ui.search.trim().toLowerCase();
  const already = new Set(heldIn(me.room).map((h) => h.id));
  const all = state.students.filter((s) => s.id > me.id && s.status === STATUS.pending && !already.has(s.id));
  const found = all.filter((s) => s.name.toLowerCase().split(' ').some((w) => w.startsWith(q)) || s.name.toLowerCase().startsWith(q));
  if (!found.length) return `<p class="soft">Nobody you can invite matches “${esc(ui.search)}”.</p>`;
  return `<div class="card list">${found.slice(0, 5).map((s) => `<div class="between"><div><div class="strong">${esc(s.name)}</div><div class="small soft">${about(s)}</div></div>${button('Invite', 'invite', { value: s.id })}</div>`).join('')}</div>
    <p class="small soft">${found.length > 5 ? `Showing 5 of ${found.length}. Type a name to find someone.` : 'Showing students ranked below you who haven’t been called yet.'}</p>`;
}

screens.roommates = () => {
  const me = student(ui.student);
  const more = canInvite(me);
  return `${header('', asStudent(me))}<main class="halves"><section class="half">${message()}
    <div class="stack">${title('Who’s living with you?')}<p class="soft">Invite up to two people. We’ll hold their beds${setup.hours ? ` for ${plural(setup.hours, 'hour')}` : ''}.</p></div>
    ${more ? `<div class="stack" style="gap:12px"><div class="search">${icon('search')}<input id="search" class="input" data-field="search" aria-label="Search students by name" placeholder="Search by name" autocomplete="off" value="${esc(ui.search)}"></div>${results(me)}</div>` : '<p>You’ve invited everyone you can for this room.</p>'}
    <div>${button('Finish', 'home', { main: true })}</div></section>
    <section class="half">${myRoom(me, true)}</section></main>`;
};

screens.home = () => {
  const me = student(ui.student);
  return `${header('', asStudent(me))}<main class="single">${message()}${title(`You’re all set, ${first(me)}`)}${myRoom(me, true)}
    <div class="stack" style="gap:0">${canInvite(me) ? link('Invite a roommate', 'roommates') : ''}${link('Choose a different room', 'move')}${link('Give up this room', 'askGiveUp')}</div></main>`;
};

screens.waiting = () => {
  const me = student(ui.student), place = state.waiting.indexOf(me.id) + 1, before = place - 1;
  return `${header('', asStudent(me))}<main class="single"><div class="mine sky"><div><div>Your place on the waiting list</div><div class="big">${nth(place)}</div><div>${before ? `${plural(before, 'person is', 'people are')} ahead of you` : 'You’re first in line'}</div></div></div>
    <div class="stack">${title(`No ${BRANCHES[me.branch]} seats left yet`)}<p class="soft">${state.finalRound ? 'You’ll get a turn if someone gives up their room.' : 'You’ll get a turn when a seat opens up, or in the final round once everyone has been called.'}</p></div>${link('Leave the waiting list', 'decline')}</main>`;
};

/* ---------- drawing ---------- */

let lastView = '';
function draw() {
  const active = document.activeElement;
  const id = active && active.id, at = active && active.selectionStart;
  const open = [...app.querySelectorAll('details')].map((d) => d.open);
  app.innerHTML = screens[ui.view]();
  if (ui.view !== lastView) {
    window.scrollTo(0, 0);
    if (lastView) app.querySelector('h1').focus();
    lastView = ui.view;
    return;
  }
  app.querySelectorAll('details').forEach((d, i) => { d.open = !!open[i]; });
  const again = id && document.getElementById(id);
  if (again) {
    again.focus({ preventScroll: true });
    if (again.tagName === 'INPUT' && again.type === 'text') again.setSelectionRange(at, at);
  }
}

function say(text, bad = false) {
  ui.message = text ? { text, bad } : null;
  document.getElementById('live').innerHTML = text;
}

function go(view, extra = {}) {
  Object.assign(ui, { view, problem: '', mis: '', search: '', room: 0, picked: [], moving: false }, extra);
}

function refresh() {
  fresh = false;
  state = engine.state();
  try {
    localStorage.setItem(SAVE_KEY, JSON.stringify({ csv, isSample, setup, shortlists, session: engine.save() }));
    saved = true;
  } catch { saved = false; }
}

// Runs one engine action, saves, and reports the outcome
function act(action, a, b, done) {
  const problem = engine.act(action, a, b);
  refresh();
  if (problem) say(esc(problem), true);
  else say((done || '') + (saved ? '' : ' (not saved: this browser blocks storage)'));
  return !problem;
}

function openChoose(id) {
  const invited = state.holds.find((h) => h.id === id);
  say('');
  const room = invited ? invited.room : shortlist(student(id)).find((no) => engine.canTake(id, no)) || 0;
  go('choose', { student: id, room, floor: room ? Math.floor(room / 100) : ui.floor });
}

// A half-full hostel, the same one every time. This seed gives a waiting list, and stops
// at a student who has an invitation and could still invite someone too.
const SEED = 1320;
function makeDemo(seed = SEED) {
  loadList(SAMPLE_CSV, true);
  setup = firstSetup();
  shortlists = {};
  engine.start(setup);
  state = engine.state();
  const random = () => { seed = (seed * 16807) % 2147483647; return seed / 2147483647; };
  play(26, random);
  for (let i = 0; i < 20 && !(state.next && engine.hasSeat(state.next) && state.holds.some((h) => h.id === state.next)); i++) play(1, random);
  fresh = true;
}

function loadList(text, sample) {
  const result = engine.loadStudents(text);
  if (!result || !result.count) {
    engine.loadStudents(csv);
    ui.problem = result ? 'No students could be read from that file, so the list hasn’t changed.' : 'That file is too large.';
    return;
  }
  csv = text;
  isSample = sample;
  roster = result;
  ui.problem = '';
}

/* ---------- actions ---------- */

const on = {
  step: (v) => { ui.step = +v; ui.problem = ''; },
  sample: () => loadList(SAMPLE_CSV, true),
  less: (k) => { setup[k] = Math.max(1, setup[k] - 1); },
  more: (k) => { setup[k] = Math.min(k === 'floors' ? 9 : 20, setup[k] + 1); },
  start: () => { if (engine.start(setup)) { refresh(); say('Allocation started'); go('dashboard', { floor: 1 }); } },
  floor: (v) => { ui.floor = +v; },

  intro: () => {
    if (!state && !isSample) return;            // don't throw away a list that is being set up
    if (!state) makeDemo();
    say('');
    go('start');
  },
  beStudent: () => {
    if (fresh) refresh();
    if (engine.hasSeat(state.next)) openChoose(state.next);
    else on.call(state.next);
  },
  peek: (id) => {
    if (fresh) refresh();
    const line = state.students.filter((s) => s.status === STATUS.pending && s.id !== state.next);
    const s = id ? student(+id) : line[Math.min(3, line.length - 1)] || student(state.next);
    say('');
    go('queue', { student: s.id });
  },
  save: (v) => {
    const me = student(ui.student), no = +v, mine = shortlist(me);
    shortlists[me.mis] = mine.includes(no) ? mine.filter((x) => x !== no) : [...mine, no].slice(0, SHORTLIST);
    refresh();
  },
  own: () => { if (fresh) { state = null; fresh = false; go('setup', { step: 3 }); } else on.askReset(); },
  askDemo: () => ask('Start a fresh demo?', 'This clears the current session, including every room and invitation. It can’t be undone.', 'Start a fresh demo', 'demo'),
  demo: () => { forget(); makeDemo(); say(''); go('start'); },

  dashboard: () => { if (fresh) refresh(); say(''); go('dashboard'); },
  call: (id) => { say(''); go('confirm', { student: +id, tries: 3 }); },
  skip: (id) => act('skip', +id, 0, `${esc(student(+id).name)} was skipped. You can call them again later`),
  finalRound: () => act('finalRound', 0, 0, 'The final round is open'),
  undo: () => { if (act('undo', 0, 0, 'Last step undone')) ui.picked = []; },
  recall: (id) => act('recall', +id, 0, `${esc(student(+id).name)} is back in line`),
  cancel: (id) => { const s = student(+id); act('cancel', s.id, 0, `${esc(s.name)} no longer has room ${s.room}`); ui.picked = []; },
  unpick: () => { ui.picked = []; },
  swap: () => { const [a, b] = ui.picked; act('swap', a, b, `Rooms ${a} and ${b} swapped`); ui.picked = []; },
  room: (v) => {
    const no = +v;
    say('');
    if (ui.view === 'queue') { on.save(v); return; }
    if (ui.view === 'choose') ui.room = ui.room === no ? 0 : no;
    else if (ui.picked.includes(no)) ui.picked = ui.picked.filter((r) => r !== no);
    else ui.picked = ui.picked.length === 2 ? [no] : [...ui.picked, no];
  },
  autofill: () => autofill(10),
  lookup: () => { say(''); go('lookup'); },

  fillMis: () => { ui.mis = student(ui.student).mis; ui.problem = ''; },
  confirm: () => {
    const me = student(ui.student);
    if (ui.mis.trim() !== me.mis) {
      ui.tries--;
      if (ui.tries > 0) { ui.problem = `That doesn’t match. ${plural(ui.tries, 'try', 'tries')} left.`; return; }
      act('skip', me.id, 0, `${esc(me.name)} was skipped after 3 wrong tries`);
      go('dashboard');
      return;
    }
    if (engine.hasSeat(me.id)) openChoose(me.id);
    else if (me.status === STATUS.waiting || act('waitlist', me.id, 0, '')) go('waiting', { student: me.id });
  },
  find: () => {
    const s = state.students.find((x) => x.mis === ui.mis.trim());
    if (!s) { ui.problem = 'No student has that MIS number.'; return; }
    if (s.status === STATUS.allocated) { say(''); go('home', { student: s.id }); }
    else if (s.id === state.next) openChoose(s.id);
    else if (s.status === STATUS.waiting) go('waiting', { student: s.id });
    else if (s.status === STATUS.pending) go('queue', { student: s.id });
    else ui.problem = 'You’re not in line for a room. Ask the hostel office to call you again.';
  },

  take: () => {
    const me = ui.student, room = ui.room;
    if (act(ui.moving ? 'change' : 'assign', me, room, `Room ${room} is yours`)) go(canInvite(student(me)) ? 'roommates' : 'home', { floor: Math.floor(room / 100) });
    else ui.room = 0;
  },
  decline: () => { const s = student(ui.student); if (act('decline', s.id, 0, `${esc(s.name)} doesn’t need a room`)) go('dashboard'); },
  invite: (id) => { if (act('invite', ui.student, +id, `Bed held for ${esc(student(+id).name)}`)) ui.search = ''; },
  uninvite: (id) => act('reject', +id, student(ui.student).room, 'Invitation withdrawn'),
  roommates: () => { say(''); go('roommates'); },
  home: () => { say(''); go('home'); },
  move: () => { say(''); go('choose', { moving: true, floor: Math.floor(student(ui.student).room / 100) }); },

  askGiveUp: () => ask(`Give up room ${student(ui.student).room}?`, 'The seat goes to the next person waiting. The hostel office can put you back in line later, but not in this room.', 'Give up my room', 'giveUp'),
  giveUp: () => { const s = student(ui.student); if (act('cancel', s.id, 0, `${esc(s.name)} gave up room ${s.room}`)) go('dashboard'); },
  askReset: () => ask('Start over?', 'This clears every room, invitation and the waiting list. It can’t be undone.', 'Clear everything', 'reset'),
  reset: () => { state = null; shortlists = {}; forget(); roster = engine.loadStudents(csv); say(''); go('setup', { step: 3 }); },
  close: () => {},
  export: () => {
    const quote = (s) => `"${(/^[=+\-@]/.test(s) ? `'${s}` : s).replace(/"/g, '""')}"`;   // no formulas in spreadsheets
    const rows = state.students.filter((s) => s.status === STATUS.allocated).map((s) => [s.id, quote(s.name), s.mis, BRANCHES[s.branch], s.reserved ? 'Reserved' : 'Open', s.room].join(','));
    const text = ['Merit no,Name,MIS,Branch,Category,Room', ...rows].join('\n');
    dialog.innerHTML = `<div class="stack"><h2 id="dialog-title">Room list</h2><p class="soft">${plural(rows.length, 'student')} with a room.</p><textarea readonly aria-label="Room list as CSV">${esc(text)}</textarea>
      <div class="row">${button('Copy', 'copy', { main: true })}${window.claude ? '' : button('Download CSV', 'download', { pic: 'download' })}${button('Close', 'close')}</div></div>`;
    dialog.showModal();
  },
};

function forget() {
  try { localStorage.removeItem(SAVE_KEY); } catch { /* nothing was stored */ }
}

function ask(question, detail, yes, action) {
  dialog.innerHTML = `<div class="stack"><h2 id="dialog-title">${question}</h2><p class="soft">${detail}</p><div class="row">${button(yes, action, { main: true })}${button('Cancel', 'close')}</div></div>`;
  dialog.showModal();
}

// Demo helper: plays the next turns with random but valid choices
function play(turns, random) {
  const pick = (list) => list[Math.floor(random() * list.length)];
  let given = 0;
  for (let i = 0; i < turns && state.next; i++) {
    const id = state.next;
    if (!engine.hasSeat(id)) engine.act('waitlist', id);
    else if (random() < 0.07) engine.act('decline', id);
    else {
      const invited = state.holds.filter((h) => h.id === id).map((h) => h.room);
      const rooms = [];
      for (let f = 1; f <= state.floors; f++) for (let r = 1; r <= state.rooms; r++) if (engine.canTake(id, f * 100 + r)) rooms.push(f * 100 + r);
      if (engine.act('assign', id, invited.length && random() < 0.8 ? pick(invited) : pick(rooms)) === '') given++;
      state = engine.state();
      const below = state.students.filter((s) => s.id > id && s.id < id + 25 && s.status === STATUS.pending);
      if (below.length && random() < 0.6) engine.act('invite', id, pick(below).id);
    }
    state = engine.state();
  }
  return given;
}

function autofill(turns) {
  const given = play(turns, Math.random);
  refresh();
  ui.picked = [];
  say(`${plural(given, 'student')} given a room`);
}

/* ---------- events ---------- */

document.addEventListener('click', async (e) => {
  const el = e.target.closest('[data-do]');
  if (!el || el.disabled) return;
  const { do: action, value } = el.dataset;
  if (action === 'copy' || action === 'download') {
    const box = dialog.querySelector('textarea');
    if (action === 'copy') {
      try { await navigator.clipboard.writeText(box.value); el.textContent = 'Copied'; } catch { box.select(); el.textContent = 'Press Ctrl+C to copy'; }
    } else {
      const a = document.createElement('a');
      a.href = URL.createObjectURL(new Blob([box.value], { type: 'text/csv' }));
      a.download = 'hostel-rooms.csv';
      a.click();
      setTimeout(() => URL.revokeObjectURL(a.href), 1000);
    }
    return;
  }
  if (dialog.open) dialog.close();
  if (action !== 'close') { on[action](value); if (action !== 'export' && !action.startsWith('ask')) draw(); }
});

document.addEventListener('submit', (e) => { e.preventDefault(); on[e.target.dataset.submit](); draw(); if (ui.problem) document.getElementById('mis').focus(); });

document.addEventListener('input', (e) => {
  const { field, value } = e.target.dataset;
  if (!field) return;
  if (field === 'seats' || field === 'reserved') setup[field][+value] = Math.min(999, parseInt(e.target.value.replace(/\D/g, ''), 10) || 0);
  else { ui[field] = e.target.value; if (field === 'mis') return; }
  draw();
});

document.addEventListener('change', async (e) => {
  if (e.target.id !== 'csv' || !e.target.files[0]) return;
  loadList(await e.target.files[0].text(), false);
  draw();
});

// Invitations can lapse while the page is open
setInterval(() => {
  if (!state || dialog.open || document.activeElement.tagName === 'INPUT') return;
  state = engine.state();
  if (ui.view === 'choose' && ui.room && !engine.canTake(ui.student, ui.room)) ui.room = 0;
  draw();
}, 60000);

/* ---------- start ---------- */

(async () => {
  try {
    engine = await loadEngine();
  } catch {
    app.innerHTML = '<main class="single"><h1>The engine couldn’t load</h1><p>This browser may not support WebAssembly. Try a current version of Chrome, Edge, Firefox or Safari.</p></main>';
    return;
  }
  let old = null;
  try { old = JSON.parse(localStorage.getItem(SAVE_KEY)); } catch { /* start fresh */ }
  if (old && typeof old.csv === 'string' && typeof old.session === 'string') {
    csv = SAMPLE_CSV;
    loadList(old.csv, old.isSample === true);
    if (engine.restore(old.session)) {
      state = engine.state();
      setup = { floors: state.floors, rooms: state.rooms, seats: state.seats, reserved: state.reserved, hours: old.setup?.hours ?? 24 };
      if (old.shortlists && typeof old.shortlists === 'object') shortlists = old.shortlists;
    }
  }
  if (!state) makeDemo();
  draw();
})();
