"use strict"
// CLI adapter for the bootstrapped compiler. All translation happens in Orku.
const fs = require("node:fs")
const os = require("node:os")
const path = require("node:path")
const { spawnSync } = require("node:child_process")
const home = path.resolve(__dirname, "../build/selfhost")

function main() {
    const [mode, file] = process.argv.slice(2)
    if (!["check", "build", "run"].includes(mode) || process.argv.length !== 4 ||
        !file || /[\r\n]/.test(file)) {
        console.error("Usage: node tools/orku-selfhost.cjs (check|build|run) file.ork")
        return 2
    }
    const compiler = path.join(home, "orku.cjs")
    if (!fs.existsSync(compiler)) {
        console.error("Bangun compiler dengan make selfhost terlebih dahulu")
        return 2
    }
    const result = spawnSync(process.execPath, [compiler], {
        input: file + "\n", maxBuffer: 64 * 1024 * 1024
    })
    if (result.error) throw result.error
    if (result.stderr.length) process.stderr.write(result.stderr)
    if (result.status !== 0) {
        process.stderr.write(result.stdout)
        return result.status ?? 1
    }
    if (mode === "check") return 0
    if (mode === "build") {
        process.stdout.write(result.stdout)
        return 0
    }
    const dir = fs.mkdtempSync(path.join(os.tmpdir(), "orku-js-"))
    try {
        const program = path.join(dir, "program.cjs")
        fs.writeFileSync(program, result.stdout)
        fs.copyFileSync(path.join(home, "orku-runtime.cjs"), path.join(dir, "orku-runtime.cjs"))
        const run = spawnSync(process.execPath, [program], { stdio: "inherit" })
        if (run.error) throw run.error
        return run.status ?? 1
    } finally {
        fs.rmSync(dir, { recursive: true, force: true })
    }
}

try { process.exitCode = main() }
catch (error) { console.error(error.message); process.exitCode = 1 }
