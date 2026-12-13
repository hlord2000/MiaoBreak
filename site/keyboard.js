// Firmware order, read across both halves from the top row down.
const base = [
  "Esc Q W E R T Y U I O P \\",
  "Tab A S D F G H J K L ; '",
  "Fn Z X C V B N M , . / Fn",
  "Caps FnSW [ ]", "Shift Space Enter Bksp", "Alt Ctrl Ctrl Alt", "Dot Del GUI Dot"
].map(row => row.split(" "));
const fn = [
  "F1 F2 F3 F4 F5 F6 F7 F8 F9 F10 F11 F12",
  "1 2 3 4 5 6 7 8 9 0 - =",
  "Fn ` PrtSc Ins Home End PgUp PgDn Menu ↑ → Fn",
  "Caps FnSW ← ↓"
].map(row => row.split(" ")).concat(base.slice(4));

const shortcuts = [
  ["P", "Batt", "Show battery levels for three seconds"],
  ["U", "Edit", "Unlock ZMK Studio over USB"],
  ["Tab", "BT1", "Select Bluetooth slot 1"],
  ["A", "BT2", "Select Bluetooth slot 2"],
  ["S", "BT3", "Select Bluetooth slot 3"],
  ["Z", "USB", "Switch output to USB"],
  ["X", "BT", "Switch output to Bluetooth"],
  ["D", "Prev", "Previous track"], ["F", "Play", "Play or pause"], ["G", "Next", "Next track"],
  ["V", "Vol−", "Volume down"], ["B", "Vol+", "Volume up"], ["N", "Mute", "Mute audio"],
  ["C", "Caps", "Activate Caps Word"],
  ["H", "Fn", "Follow the Fn layer lighting"], ["J", "Wave", "Wave lighting"],
  ["K", "Off", "Turn off decorative lighting"], ["L", "Test", "Test all 26 LED channels"],
  ["M", "Rpl", "Ripple lighting"], [",", "Rain", "Rain lighting"],
  [".", "Brth", "Breathing lighting"], ["/", "Act", "Reactive lighting"],
  ["[", "−", "Lower brightness"], ["]", "+", "Raise brightness"],
  ["R", "Hue", "Cycle the active output color"], ["T", "Pal", "Change palette and clear color overrides"],
  ["Y", "Rate", "Change animation speed"], ["Q", "Rst", "Reset lighting preferences only"],
  ["W", "Boot", "Restart the left controller"],
  ["E", "L↓", "Enter the left bootloader"], ["I", "R↓", "Enter the right bootloader"]
];
const actions = new Map(shortcuts.map(([key, label, action]) => [key, {label, action}]));
const dot = base.map(row => row.map(key => key === "Dot" ? key : actions.get(key)?.label || ""));
const hints = [
  "Hold Fn for the function layer. Tap FnSW to lock it.",
  "Hold Fn to reverse the current layer. Release to return.",
  "Hold either Dot key. Holding Tab, A or S for three seconds clears that Bluetooth bond."
];

// Left keycap centers and angles in the manual’s SVG coordinates. Mirror for the right.
const centers = [
  [[82.5,153.6,-4],[103.7,150.4,-4],[125.3,140.9,-6],[146.5,135.9,-7],[168.2,131.6,-8],[190,127.3,-9]],
  [[79.7,175.8,-4],[102,172.7,-4],[124.9,163.1,-6],[147.2,158.1,-7],[170.2,153.8,-8],[193.2,149.6,-9]],
  [[76.9,198.1,-4],[100.4,195,-4],[124.5,185.4,-6],[148,180.4,-7],[172.2,176.1,-8],[196.3,171.9,-9]],
  [[124.4,204.6,-6],[145.7,200.2,-8]], [[176.1,204.8,20],[200.6,205.5,20]],
  [[197.6,238.9,-36],[220.8,222.2,-36]], [[213,260.8,-36],[236.2,244.1,-36]]
];
const buttons = document.querySelectorAll(".layers button");
function showLayer(index) {
  buttons.forEach((button, i) => button.setAttribute("aria-pressed", i === index));
  document.querySelector("#hint").textContent = hints[index];
  const svg = document.querySelector("#legends");
  const rows = document.querySelector("#rows");
  svg.replaceChildren();
  rows.replaceChildren();
  [base, fn, dot][index].forEach((row, r) => {
    const description = document.createElement("p");
    description.textContent = row.map((key, i) =>
      index === 2 ? actions.get(base[r][i])?.action || key || "—" : key
    ).join(" · ");
    rows.append(description);
    row.forEach((key, i) => {
      if (!key) return;
      const right = i >= row.length / 2;
      const [x,y,angle] = centers[r][right ? row.length - 1 - i : i];
      const label = document.createElementNS(svg.namespaceURI, "text");
      label.setAttribute("transform", `translate(${right ? 595-x : x} ${y}) rotate(${right ? -angle : angle})`);
      label.setAttribute("font-size", Math.min(7, 21 / key.length));
      if (index === 2 || key === "Dot" || key === "Fn") label.setAttribute("fill", "#58efb2");
      label.textContent = key === "Dot" ? "●" : key;
      svg.append(label);
    });
  });
  stackHalves();
}
buttons.forEach((button, index) => button.onclick = () => showLayer(index));
document.querySelector("#show-dot").onclick = () => showLayer(2);


const search = document.querySelector("input");
function filterShortcuts() {
  const results = document.querySelector("#results");
  const term = search.value.trim().toLowerCase().replace(/^dot\s*\+\s*/, "");
  results.replaceChildren();
  for (const [key, label, action] of shortcuts) {
    const match = term.length === 1 ? key.toLowerCase() === term :
      [key, label, action].some(value => value.toLowerCase().includes(term));
    if (!match) continue;
    const row = document.createElement("div");
    const combo = document.createElement("kbd");
    combo.textContent = "Dot + " + key;
    const text = document.createElement("span");
    text.textContent = action + (label.startsWith("BT") && label.length === 3 ? ". Hold 3s to clear this bond." : "");
    row.append(combo, text);
    results.append(row);
  }
  if (!results.childElementCount) results.textContent = "No matching shortcuts. Try a key or “lighting”.";
}
search.oninput = filterShortcuts;
filterShortcuts();

// Stack the halves on narrow screens without shrinking the legends.
const narrow = matchMedia("(max-width: 560px)");
function stackHalves() {
  const board = document.querySelector(".board");
  board.querySelectorAll(".right").forEach(node => node.remove());
  if (!narrow.matches) return;
  for (const original of [...board.children]) {
    const copy = original.cloneNode(true);
    copy.removeAttribute("id");
    copy.classList.add("right");
    copy.setAttribute("aria-hidden", "true");
    board.append(copy);
  }
}
narrow.onchange = stackHalves;
showLayer(0);
