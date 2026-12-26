import keys from "./keys.js";
import { parts } from "./parts.js";

// Treat even launcher-generated data as untrusted. Rebuild every stored object.
const runtime = {
  revision: /^[a-f0-9]{7,40}$/, gpu_failure: /^[A-F0-9]{8}$/,
  launch: /^(starting|started|failed|exit_[A-F0-9]{8})$/,
  card_source: /^(default|override|fallback|selected)$/,
  profile: /^(original|original_hd|enhanced)$/, dxr: /^(ready|fallback|failed)$/,
  renderer_device: /^(software|D3D12)$/, audio: /^(unavailable|WASAPI)$/,
  wheel: /^(absent|directinput|directinput_ffb)$/, hdr_output: /^(HDR10|SDR fallback)$/,
  disc: /^(unknown|US 1\.01|US 1\.00|US|Online \/ Spec II)$/,
  import: /^(unknown|save folder|card folder|ZIP|PSU|card image)$/,
};
for (const key of ("cpu_threads ram_gb wine vendor model vram_mb refresh_hz retail_data_size_ok retail_garage_size_ok " +
  "specii_files ztune_active rygar_active mods overrides additions conflicts card_error retail_data retail_garage " +
  "specii_data specii_garage interpolation_allowed uncapped_physics camera_kind specii_cache driver_entry_shown").split(" "))
  runtime[key] = /^-?\d{1,10}$/;

function matches(value, pattern) {
  return typeof value === "string" && pattern.test(value);
}
function event(line) {
  if (!matches(line, /^\d+\.\d+  .{1,160}$/)) return false;
  const label = line.slice(line.indexOf("  ") + 2);
  const change = /^changed (\w+)=-?\d+(?:\.\d+)?(?:E[+-]?\d+)?$/.exec(label);
  if (change) return keys.settings.includes(change[1]);
  return [
    /^(card_operation=\d+ result=-?\d+|camera_kind=-?\d{1,2}|retail_write_bytes=\d+)$/,
    /^(garage|retail save|Spec II save) read \d+ of \d+ bytes$/,
    /^lighting=\d+ traced=\d+ no_geometry=\d+ target=\d+x\d+ occlusion=\d+x\d+ depth=\d+$/,
    /^(legacy renderer overrides native effects and MSAA|unfinished graphics features disabled by build|shader cache unreadable|shader cache write failed|renderer failure)$/,
    /^(weather start \d\d:\d\d|painted shadows (removed|restored)|chase camera (on|off)|XInput (disconnected|connected))$/,
    /^(load \w{1,48} \w{1,64} grid=\d{1,2}|(starts( \(B-Spec\))?|replay) first=\w{1,32})$/,
    /^(race: over|mode: (menu|single_race|replay)|page: (Load|Movie|Top|Entry|Home|Map|Save|After)Root)$/,
    /^(card write failed|GPU stalled|no drawing for 10 seconds)$/,
  ].some(re => re.test(label));
}

export function sanitize(d) {
  const numeric = (obj, names) => Object.fromEntries(names.filter(k => Number.isFinite(obj?.[k])).map(k => [k, obj[k]]));
  const select = (obj, rules) => Object.fromEntries(Object.entries(rules)
    .filter(([k, re]) => matches(obj?.[k], re)).map(([k]) => [k, obj[k]]));
  const known = (list, names) => Array.isArray(list) ? [...new Set(list.filter(x => names.includes(x)))] : [];
  const version = /^(unknown|\d{1,5}(\.\d{1,5}){2,3})$/;
  return {
    schema: 2, ...select(d, { game: version, launcher: version, edition: /^(retail|specii)$/,
      exit: /^(no_exit_record|ended|fatal|0x[A-F0-9]{8})$/ }),
    ...numeric(d, ["lastSeconds"]),
    race: { ...numeric(d.race, ["cars", "weatherSeed", "weatherDay", "weatherMonth"]),
      ...select(d.race, { course: /^\w{1,48}$/, event: /^\w{1,64}$/, firstCar: /^\w{1,32}$/, phase: /^(starts( \(B-Spec\))?|replay)$/ }) },
    requestedOverrides: numeric(d.requestedOverrides, keys.settings), settings: numeric(d.settings, keys.settings),
    runtime: select(d.runtime, runtime), rygarOptions: numeric(d.rygarOptions, keys.options),
    rygarOff: known(d.rygarOff, keys.rygar), evoOff: known(d.evoOff, keys.evo),
    events: d.events.filter(event).slice(-128),
    performance: d.performance.filter(x => matches(x, /^\d+\.\d+  frames=\d+ fps=\d+\.\d+ p99_ms=\d+ over_33ms=\d+ vsync=[01]( gpu_ms=\d+\.\d+)?$/)).slice(-12),
    stack: Array.isArray(d.stack) ? d.stack.filter(x => matches(x, /^gt4pc(-specii)?\.exe\+[a-f0-9]{1,16}$/i)).slice(0, 24) : [],
  };
}

async function digest(bytes) {
  const hash = await crypto.subtle.digest("SHA-256", bytes);
  return Array.from(new Uint8Array(hash), x => x.toString(16).padStart(2, "0")).join("");
}

export async function bundle({ events, performance, stack, ...configuration }, limit) {
  const files = [], manifest = [];
  async function add(name, bytes) {
    const sha256 = await digest(bytes);
    files.push({ name, bytes, sha256 });
    return { name, size: bytes.length, sha256 };
  }
  for (const [name, data] of [["diagnostics.json", configuration], ["events.json", { events, performance, stack }]]) {
    const text = JSON.stringify(data, null, 2);
    const bytes = new TextEncoder().encode(text);
    const chunks = [];
    for (const part of parts(name, text, limit)) chunks.push(await add(part.name, part.bytes));
    manifest.push({ name, size: bytes.length, sha256: await digest(bytes), parts: chunks });
  }
  await add("manifest.json", new TextEncoder().encode(JSON.stringify({ schema: 1, files: manifest }, null, 2)));
  return files;
}
