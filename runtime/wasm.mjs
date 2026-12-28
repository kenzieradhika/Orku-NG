// Shared browser and Node host. Handles are local to one execution.
// Interning makes i64.eq compare strings by value, including computed text.
export async function runOrku(bytes, write = line => console.log(line)) {
    const strings = []
    const ids = new Map()
    const decoder = new TextDecoder("utf-8", { fatal: true, ignoreBOM: true })
    let memory
    class Stop { constructor(status) { this.status = status } }
    function intern(value) {
        if (!ids.has(value)) {
            ids.set(value, BigInt(strings.length))
            strings.push(value)
        }
        return ids.get(value)
    }
    function display(value, kind) {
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
