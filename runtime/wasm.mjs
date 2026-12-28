// Shared browser and Node host. Handles are local to one execution.
// Interning makes i64.eq compare strings by value, including computed text.
export async function runOrku(bytes, write = line => console.log(line), io = {}) {
    const strings = []
    const ids = new Map()
    const decoder = new TextDecoder("utf-8", { fatal: true, ignoreBOM: true })
    let memory, succeeded = false
    class Stop { constructor(status) { this.status = status } }
    function intern(value) {
        if (!ids.has(value)) {
            ids.set(value, BigInt(strings.length))
            strings.push(value)
        }
        return ids.get(value)
    }
    const heap = []
    const bits = new DataView(new ArrayBuffer(8))
    function fixed(value) {
        bits.setBigInt64(0, value)
        const n = bits.getFloat64(0)
        if (Number.isInteger(n)) return BigInt(n).toString() + ".0"
        const [digits, exponent] = Math.abs(n).toString().split("e-")
        if (!exponent) return n.toString()
        return (n < 0 ? "-" : "") + "0." + "0".repeat(Number(exponent) - 1) + digits.replace(".", "")
    }
    function display(value, kind) {
        if (kind === 3n) return fixed(value)
        if (kind === 164n) return BigInt.asUintN(64, value).toString()
        if (kind === 4n) return value + "ms"
        if (kind === 2n) return strings[value]
        if (kind === 1n) return value ? "true" : "false"
        return value.toString()
    }
    function fault(code) { throw new Error("R" + code) }
    const orku = {
        text(offset, size) {
            return intern(decoder.decode(new Uint8Array(memory.buffer, Number(offset), Number(size))))
        },
        concat(a, b) { return intern(strings[a] + strings[b]) },
        format(value, kind) { return intern(display(value, kind)) },
        out(value, kind) { write(display(value, kind)); return 0n },
        mul(a, b) {
            const product = a * b
            if (BigInt.asIntN(64, product) !== product) fault(302)
            return product
        },
        length(a) { return BigInt(Array.from(strings[a]).length) },
        upper(a) { return intern(strings[a].replace(/[a-z]/g, c => c.toUpperCase())) },
        lower(a) { return intern(strings[a].replace(/[A-Z]/g, c => c.toLowerCase())) },
        at(a, i) {
            const char = Array.from(strings[a])[i]
            if (char === undefined) fault(303)
            return intern(char)
        },
        contains(a, b) { return strings[a].includes(strings[b]) ? 1n : 0n },
        trim(a) { return intern(strings[a].replace(/^[ \t\r\n]+|[ \t\r\n]+$/g, "")) },
        // Put is used only during construction. Later writes create a new
        // object, so nested records and iteration snapshots can share handles.
        new(kind) { return BigInt(heap.push(kind === 5n ? [] : Object.create(null)) - 1) },
        put(id, field, value) {
            if (field === 0n) heap[id].push(value)
            else heap[id][field] = value
            return id
        },
        lookup(id, index) {
            const result = heap[id][index]
            if (result === undefined) fault(303)
            return result
        },
        replace(id, index, value) {
            const original = heap[id]
            const copy = Array.isArray(original) ? original.slice() : { ...original }
            copy[index] = value
            return BigInt(heap.push(copy) - 1)
        },
        combine(a, b) { return BigInt(heap.push(heap[a].concat(heap[b])) - 1) },
        lengthOf(id) { return BigInt(heap[id].length) },
        fallback(id, other) { return heap[id][0] ?? other },
        checked(a, b, op, kind) {
            const unsigned = kind > 100n
            const width = Number(unsigned ? kind - 100n : kind)
            const narrow = unsigned ? BigInt.asUintN : BigInt.asIntN
            a = narrow(width, a)
            b = narrow(width, b)
            if (op >= 5n) return [a === b, a !== b, a < b, a <= b, a > b, a >= b][op - 5n] ? 1n : 0n
            if ((op === 3n || op === 4n) && !b) fault(301)
            const result = op === 0n ? a + b : op === 1n ? a - b : op === 2n ? a * b : op === 3n ? a / b : a % b
            if (narrow(width, result) !== result) fault(302)
            return result
        },
        ask(prompt) {
            const line = io.ask?.(strings[prompt])
            if (typeof line !== "string") fault(305)
            return intern(line)
        },
        parse(id) {
            const s = strings[id]
            succeeded = /^[+-]?[0-9]+$/.test(s)
            if (!succeeded) return 0n
            const value = BigInt(s)
            succeeded = value === BigInt.asIntN(64, value)
            return succeeded ? value : 0n
        },
        file(id) {
            const name = strings[id]
            const contents = name.includes("\0") ? undefined : io.files?.get(name)
            succeeded = typeof contents === "string"
            return succeeded ? intern(contents) : 0n
        },
        ok() { return succeeded ? 1n : 0n },
        fault,
        stop(status) {
            if (status < 0n || status > 125n) fault(307)
            throw new Stop(Number(status))
        }
    }
    const module = bytes instanceof WebAssembly.Module ? bytes : await WebAssembly.compile(bytes)
    const instance = await WebAssembly.instantiate(module, { orku })
    memory = instance.exports.memory
    try {
        instance.exports.run()
        return 0
    } catch (e) {
        if (e instanceof Stop) return e.status
        throw e
    }
}
