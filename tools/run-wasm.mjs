import { readFile } from "node:fs/promises"
import { runOrku } from "../runtime/wasm.mjs"

if (process.argv.length !== 3) {
    console.error("Usage: node tools/run-wasm.mjs program.wasm")
    process.exitCode = 2
} else {
    try {
        process.exitCode = await runOrku(await readFile(process.argv[2]))
    } catch (error) {
        console.error(error.message)
        process.exitCode = 1
    }
}
