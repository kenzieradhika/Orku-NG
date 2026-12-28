import { readFile } from "node:fs/promises"
import { readSync } from "node:fs"
import { runOrku } from "../runtime/wasm.mjs"

const decoder = new TextDecoder("utf-8", { fatal: true, ignoreBOM: true })
let pending = Buffer.alloc(0)
function ask(prompt) {
    process.stdout.write(prompt)
    const chunks = []
    let terminated = false
    while (true) {
        const newline = pending.indexOf(10)
        if (newline !== -1) {
            terminated = true
            chunks.push(pending.subarray(0, newline))
            pending = pending.subarray(newline + 1)
            break
        }
        if (pending.length) chunks.push(pending)
        const buffer = Buffer.alloc(4096)
        const size = readSync(0, buffer, 0, buffer.length, null)
        pending = buffer.subarray(0, size)
        if (!size) {
            if (!chunks.length) return null
            break
        }
    }
    try {
        const line = decoder.decode(Buffer.concat(chunks))
        return terminated ? line.replace(/\r$/, "") : line
    } catch { return null }
}

const args = process.argv.slice(3)
if (!process.argv[2] || args.length % 2 || args.some((v, i) => i % 2 === 0 && v !== "--file")) {
    console.error("Usage: node tools/run-wasm.mjs program.wasm [--file path] ...")
    process.exitCode = 2
} else {
    try {
        const files = new Map()
        for (let i = 1; i < args.length; i += 2) {
            files.set(args[i], decoder.decode(await readFile(args[i])))
        }
        process.exitCode = await runOrku(await readFile(process.argv[2]), console.log, { ask, files })
    } catch (error) {
        console.error(error.message)
        process.exitCode = 1
    }
}
