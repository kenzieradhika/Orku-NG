"use strict"
// Runtime for Orku-generated CommonJS programs. No parser, type checker or compiler.
const fs = require("node:fs")
const decoder = new TextDecoder("utf-8", { fatal: true, ignoreBOM: true })
const failed = Symbol("failed")
class Stop { constructor(status) { this.status = status } }
class Fault extends Error {}
class Narrow {
    constructor(value, type) { this.value = value; this.type = type }
}
class Duration { constructor(ms) { this.ms = ms } }

function fault(code) { throw new Fault(code) }
function run(main) {
    try { main() }
    catch (e) {
        if (e instanceof Stop) process.exitCode = e.status
        else if (e instanceof Fault) {
            console.error(e.message)
            process.exitCode = 1
        } else throw e
    }
}
function stop(n) {
    if (n < 0n || n > 125n) fault("R307")
    throw new Stop(Number(n))
}
function caught(e) {
    if (!(e instanceof Fault)) throw e
    return e.message
}
function unwrap(value) {
    if (value === failed) fault("R306")
    return value
}
function integer(n) {
    if (BigInt.asIntN(64, n) !== n) fault("R302")
    return n
}
function narrow(n, type) {
    if (n instanceof Narrow) n = n.value
    const bits = Number(type.slice(1))
    const cast = type[0] === "u" ? BigInt.asUintN : BigInt.asIntN
    if (cast(bits, n) !== n) fault("R302")
    return new Narrow(n, type)
}
function neg(x) {
    if (x instanceof Narrow) return narrow(-x.value, x.type)
    return typeof x === "number" ? -x : integer(-x)
}
function op(symbol, x, y) {
    const type = x instanceof Narrow ? x.type : y instanceof Narrow ? y.type : null
    if (x instanceof Narrow) x = x.value
    if (y instanceof Narrow) y = y.value
    if (x instanceof Duration) x = x.ms
    if (y instanceof Duration) y = y.ms
    switch (symbol) {
    case "==": return x === y
    case "!=": return x !== y
    case "<": return x < y
    case "<=": return x <= y
    case ">": return x > y
    case ">=": return x >= y
    case "..": return { start: x, end: y }
    case "+":
        if (Array.isArray(x)) return x.concat(y)
        if (typeof x === "string") return x + y
        break
    case "/": case "%":
        if (y === 0n || y === 0) fault("R301")
        break
    }
    const n = symbol === "+" ? x + y : symbol === "-" ? x - y :
        symbol === "*" ? x * y : symbol === "/" ? x / y : x % y
    if (typeof n === "number") {
        if (!Number.isFinite(n)) fault("R302")
        return n
    }
    return type ? narrow(n, type) : integer(n)
}
function* iterate(source) {
    if (Array.isArray(source)) { yield* source; return }
    if (typeof source === "bigint") {
        if (source < 0n) fault("R304")
        for (let i = 0n; i < source; ++i) yield i
    } else {
        for (let i = source.start; i <= source.end; ++i) yield i
    }
}
function get(array, index) {
    if (index < 0n || index >= array.length) fault("R303")
    return array[index]
}
// Validate selectors before evaluating the RHS and copy just the modified path.
function edit(base, keys) {
    const path = []
    for (const key of keys) {
        path.push(base)
        base = Array.isArray(base) ? get(base, key) : base[key]
    }
    return value => {
        if (base instanceof Narrow) value = narrow(value, base.type)
        for (let i = keys.length - 1; i >= 0; --i) {
            const parent = path[i]
            const copy = Array.isArray(parent) ? parent.slice() : { ...parent }
            copy[keys[i]] = value
            value = copy
        }
        return value
    }
}
function show(value) {
    if (value instanceof Duration) return value.ms + "ms"
    if (value instanceof Narrow) return String(value.value)
    if (typeof value !== "number") return String(value)
    if (Number.isInteger(value)) return BigInt(value) + ".0"
    const [digits, exponent] = Math.abs(value).toString().split("e-")
    if (!exponent) return value.toString()
    return (value < 0 ? "-" : "") + "0." + "0".repeat(Number(exponent) - 1) + digits.replace(".", "")
}
function ask(prompt) {
    process.stdout.write(prompt)
    const bytes = []
    const buf = Buffer.alloc(1)
    while (true) {
        if (!fs.readSync(0, buf, 0, 1, null)) {
            if (!bytes.length) fault("R305")
            break
        }
        if (buf[0] === 10) {
            if (bytes.at(-1) === 13) bytes.pop()
            break
        }
        bytes.push(buf[0])
    }
    try { return decoder.decode(Uint8Array.from(bytes)) } catch { fault("R305") }
}
function quote(s) {
    return '"' + s.replace(/[\x00-\x1f"\\]/g, ch =>
        ch === '"' || ch === '\\' ? '\\' + ch : '\\u' + ch.charCodeAt(0).toString(16).padStart(4, '0')) + '"'
}
// Cache large strings during repeated Unicode indexing of a source file.
const cache = new Map()
function chars(s) {
    if (s.length < 256) return Array.from(s)
    if (!cache.has(s)) {
        if (cache.size >= 8) cache.delete(cache.keys().next().value)
        cache.set(s, Array.from(s))
    }
    return cache.get(s)
}
const lib = {
    len: s => BigInt(Array.isArray(s) ? s.length : chars(s).length),
    int(s) {
        if (!/^[+-]?[0-9]+$/.test(s)) return failed
        const n = BigInt(s)
        return BigInt.asIntN(64, n) === n ? n : failed
    },
    "file.read"(path) {
        try { return decoder.decode(fs.readFileSync(path)) } catch { return failed }
    },
    "file.exists": path => fs.existsSync(path),
    "file.create"(path, body) {
        try { fs.writeFileSync(path, body, { flag: "wx", mode: 0o600 }); return true }
        catch { return false }
    },
    "string.at": (s, i) => get(chars(s), i),
    "string.contains": (s, sub) => s.includes(sub),
    "string.upper": s => s.replace(/[a-z]/g, c => c.toUpperCase()),
    "string.lower": s => s.replace(/[A-Z]/g, c => c.toLowerCase()),
    "string.trim": s => s.replace(/^[ \t\n\r]+|[ \t\n\r]+$/g, ""),
    "math.abs": x => x < 0n ? integer(-x) : x,
    "math.min": (x, y) => x < y ? x : y,
    "math.max": (x, y) => x > y ? x : y,
    "math.sign": x => x < 0n ? -1n : x > 0n ? 1n : 0n,
    "time.now": () => BigInt(Date.now()),
    "json.quote": quote,
    "json.valid"(s) { try { JSON.parse(s); return true } catch { return false } },
    some: value => ({ value }),
    none: () => null,
    present: x => x !== null,
    valueOr: (x, fallback) => x === null ? fallback : x.value
}
module.exports = {
    run, stop, caught, failed, unwrap, op, neg, narrow, iterate, get, edit, show, ask, lib,
    assigned: (old, value) => old instanceof Narrow ? narrow(value, old.type) : value,
    out: value => console.log(show(value)),
    raise: message => fault("R308 " + message),
    duration: ms => new Duration(ms)
}
