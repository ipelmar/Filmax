const premiere = require("premierepro");
const { entrypoints } = require("uxp");

const groups = [
  ["Color", [["Exposure (EV)", -8, 8, 0], ["Print Density", -1, 1, 0], ["Look Strength", 0, 100, 100]]],
  ["Light", [["Halation", 0, 100, 35], ["Bloom", 0, 100, 25]]],
  ["Texture", [["Grain", 0, 100, 20], ["Grain Size", 0.3, 8, 1.6]]],
];
const status = document.getElementById("status");
const controls = document.getElementById("controls");
const refresh = document.getElementById("refresh");
let target;
let pending = false;

function element(tag, parent, text) {
  const node = document.createElement(tag);
  if (text !== undefined) node.textContent = text;
  parent.appendChild(node);
  return node;
}

const fields = groups.map(([title, settings]) => {
  const section = element("section", controls);
  const header = element("div", section);
  header.className = "section-header";
  element("h2", header, title);
  const reset = element("button", header, "Reset");
  const rows = settings.map(([name, min, max, initial], index) => {
    const label = element("label", section, name);
    label.className = "row";
    const input = element("input", label);
    input.type = "number";
    input.min = min;
    input.max = max;
    input.step = 0.01;
    input.id = title + "-" + index;
    label.htmlFor = input.id;
    input.addEventListener("change", () => edit([[name, input.valueAsNumber]], "Filmax " + name));
    return { name, initial, min, max, input };
  });
  reset.addEventListener("click", () =>
    edit(rows.filter(row => !row.input.disabled).map(row => [row.name, row.initial]), "Reset Filmax " + title));
  return { reset, rows };
});

async function findSelection() {
  const project = await premiere.Project.getActiveProject();
  const sequence = project && await project.getActiveSequence();
  if (!sequence) throw new Error("Open a Premiere sequence.");
  const selection = await sequence.getSelection();
  const items = selection ? await selection.getTrackItems() : [];
  const matches = [];
  for (const item of items) {
    if (typeof item.getComponentChain !== "function") continue;
    const chain = await item.getComponentChain();
    if (!chain) continue;
    const count = await chain.getComponentCount();
    for (let index = 0; index < count; index++) {
      const component = await chain.getComponentAtIndex(index);
      if (await component.getMatchName() === "Filmax Film Emulator") matches.push({ item, component });
    }
  }
  if (matches.length !== 1) throw new Error("Select one clip with a single Filmax effect.");
  const { item, component } = matches[0];
  const params = new Map();
  const count = await component.getParamCount();
  for (let index = 0; index < count; index++) {
    const param = await component.getParam(index);
    if (param) params.set(param.displayName, param);
  }
  return { project, item, params };
}

async function display() {
  for (const { reset, rows } of fields) {
    let editable = false;
    for (const row of rows) {
      const param = target && target.params.get(row.name);
      const keyframe = param && await param.getStartValue();
      const value = keyframe && keyframe.value;
      const number = typeof value === "number" ? value : value && value.value;
      row.input.value = Number.isFinite(number) ? Number(number.toFixed(2)) : "";
      row.input.disabled = !Number.isFinite(number) || await param.isTimeVarying();
      editable ||= !row.input.disabled;
    }
    reset.disabled = !editable;
  }
}

async function readSelection() {
  if (pending) return;
  pending = true;
  target = undefined;
  try {
    target = await findSelection();
    status.textContent = "Controlling " + await target.item.getName();
    await display();
    if (fields.every(group => group.reset.disabled)) {
      status.textContent += " · No editable parameters. Check for keyframes or an incompatible effect build.";
    }
  } catch (error) {
    target = undefined;
    status.textContent = error.message;
    await display();
  } finally {
    pending = false;
  }
}

async function edit(updates, label) {
  if (!target || pending || !updates.length) return;
  pending = true;
  try {
    const { project, item, params } = target;
    if (!await item.getIsSelected()) {
      target = undefined;
      throw new Error("Selection changed. Click Read selection.");
    }
    const edits = [];
    for (const [name, value] of updates) {
      const row = fields.flatMap(group => group.rows).find(field => field.name === name);
      const param = params.get(name);
      if (!Number.isFinite(value) || value < row.min || value > row.max) {
        throw new Error("Enter a value between " + row.min + " and " + row.max + ".");
      }
      if (!param || await param.isTimeVarying()) throw new Error(name + " is unavailable or keyframed.");
      edits.push({ param, value });
    }
    let committed;
    project.lockedAccess(() => {
      committed = project.executeTransaction(action => {
        for (const { param, value } of edits) {
          action.addAction(param.createSetValueAction(param.createKeyframe(value), false));
        }
      }, label);
    });
    if (!await committed) throw new Error("Premiere rejected the edit.");
    status.textContent = label + " updated.";
  } catch (error) {
    status.textContent = error.message;
  } finally {
    try {
      await display();
    } catch (error) {
      target = undefined;
      await display();
      status.textContent = "Click Read selection to reconnect. " + error.message;
    }
    pending = false;
  }
}

refresh.addEventListener("click", readSelection);
entrypoints.setup({ panels: { "filmax-grading": { show: readSelection } } });
display();
