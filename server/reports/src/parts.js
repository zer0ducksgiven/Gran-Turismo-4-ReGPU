// Split by encoded size, always between Unicode characters. Concatenate in
// filename order to recover the exact original bytes, including line endings.
export function* parts(name, text, limit = 1024 * 1024) {
  if (!Number.isSafeInteger(limit) || limit < 4) throw new RangeError("Invalid part size");
  const bytes = new TextEncoder().encode(text);
  if (bytes.length <= limit) {
    yield { name, bytes };
    return;
  }
  let index = 0;
  for (let start = 0; start < bytes.length;) {
    let end = Math.min(start + limit, bytes.length);
    while (end < bytes.length && (bytes[end] & 0xc0) === 0x80) end--;
    yield { name: name + ".part" + String(++index).padStart(4, "0"), bytes: bytes.subarray(start, end) };
    start = end;
  }
}
