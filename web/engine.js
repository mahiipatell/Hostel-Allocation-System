/* Loads the C engine (compiled to WebAssembly) and wraps its functions.
   Text goes in through one shared input box and comes back as C strings. */

const ACTION = { assign: 0, change: 1, waitlist: 2, decline: 3, skip: 4, recall: 5, cancel: 6, invite: 7, reject: 8, swap: 9, finalRound: 10, undo: 11 };
const STATUS = { pending: 0, allocated: 1, waiting: 2, declined: 3, skipped: 4 };

async function loadEngine() {
  const bytes = Uint8Array.from(atob(HOSTEL_WASM), (c) => c.charCodeAt(0));
  const none = () => 0; // the engine never prints, so these are not used
  const { instance } = await WebAssembly.instantiate(bytes, {
    wasi_snapshot_preview1: { fd_close: none, fd_seek: none, fd_write: none, proc_exit: () => { throw new Error('The engine stopped.'); } },
  });
  const c = instance.exports;
  c._initialize();

  const read = (at) => {
    const memory = new Uint8Array(c.memory.buffer);
    return new TextDecoder().decode(memory.slice(at, memory.indexOf(0, at)));
  };
  const write = (text) => {
    const data = new TextEncoder().encode(text);
    if (data.length >= c.web_input_size()) return false;
    const memory = new Uint8Array(c.memory.buffer);
    memory.set(data, c.web_input());
    memory[c.web_input() + data.length] = 0;
    return true;
  };
  const now = () => Math.floor(Date.now() / 1000);
  const config = (s) => [s.floors, s.rooms, ...s.seats, ...s.reserved, s.hours];

  return {
    loadStudents: (csv) => (write(csv) ? JSON.parse(read(c.web_load_students())) : null),
    check: (setup) => read(c.web_check(...config(setup))),
    start: (setup) => c.web_start(...config(setup)) === 1,
    save: () => read(c.web_save()),
    restore: (text) => write(text) && c.web_restore() === 1,
    state: () => JSON.parse(read(c.web_state(now()))),
    canTake: (id, room) => c.web_can_take(id, room) === 1,
    hasSeat: (id) => c.web_has_seat(id) === 1,
    // Returns '' when it worked, otherwise the reason in words
    act: (action, a = 0, b = 0) => {
      const result = c.web_do(ACTION[action], a, b, now());
      return result === 0 ? '' : read(c.web_message(result));
    },
  };
}
