const vscode = require('vscode')
const path = require('node:path')
const { execFile } = require('node:child_process')

const docs = {
  use: 'Impor modul bawaan atau berkas .ork lokal.',
  enum: 'Deklarasikan varian bernama, misalnya enum Status { Draft, Published }.',
  type: 'Deklarasikan tipe record.',
  out: 'Cetak nilai dengan akhir baris.',
  give: 'Kembalikan hasil fungsi.',
  check: 'Cocokkan nilai dengan pola. Akhiri dengan _ => ...',
  when: 'Jalankan blok jika kondisi benar.',
  each: 'Ulangi blok untuk setiap elemen list atau rentang.',
  len: 'Hitung elemen list atau titik kode Unicode.',
  'string.trim': 'Hilangkan spasi ASCII di kedua ujung teks.',
  'string.byteLen': 'Jumlah byte UTF-8.',
  'string.byteAt': 'Byte UTF-8 pada indeks mulai nol, atau -1 jika di luar batas.',
  'json.quote': 'Ubah String menjadi literal string JSON.',
  'time.nowMillis': 'Waktu Unix dalam milidetik.',
  'file.exists': 'Periksa keberadaan jalur.',
  'file.read': 'Baca berkas UTF-8. Tangani kegagalan dengan else.'
}

exports.activate = context => {
  const selector = { scheme: 'file', language: 'orku' }
  const errors = vscode.languages.createDiagnosticCollection('orku')
  context.subscriptions.push(errors,
    vscode.languages.registerCompletionItemProvider(selector, {
      provideCompletionItems(doc, pos) {
        const range = doc.getWordRangeAtPosition(pos, /[A-Za-z_][\w.]*/)
        return Object.entries(docs).map(([key, info]) => {
          const item = new vscode.CompletionItem(key)
          item.documentation = info
          if (range) item.range = range
          return item
        })
      }
    }, '.'),
    vscode.languages.registerHoverProvider(selector, {
      provideHover(doc, pos) {
        const range = doc.getWordRangeAtPosition(pos, /[A-Za-z_][\w.]*/)
        const word = range && doc.getText(range)
        if (Object.hasOwn(docs, word)) return new vscode.Hover(docs[word], range)
      }
    }),
    vscode.workspace.onDidCloseTextDocument(doc => errors.delete(doc.uri)),
    vscode.workspace.onDidSaveTextDocument(doc => {
      if (!vscode.workspace.isTrusted || !vscode.languages.match(selector, doc)) return
      errors.delete(doc.uri)
      const cli = vscode.workspace.getConfiguration('orku').get('compilerPath', '')
      if (!path.isAbsolute(cli)) return
      const version = doc.version
      execFile(cli, ['check', doc.fileName], { timeout: 5000 }, (err, _, stderr) => {
        if (doc.isClosed || version !== doc.version || !err) return
        const match = /^([ER]\d+)  (.+):(\d+):(\d+)  (.*)/.exec(stderr)
        if (!match || match[2] !== doc.fileName) {
          vscode.window.showWarningMessage(stderr.trim() || err.message)
          return
        }
        const [, code, , line, col, message] = match
        const row = doc.lineAt(Math.min(doc.lineCount - 1, Number(line) - 1))
        const offset = Array.from(row.text).slice(0, Number(col) - 1).join('').length
        const where = new vscode.Range(row.lineNumber, offset, row.lineNumber, offset + 1)
        const diagnostic = new vscode.Diagnostic(where, message)
        diagnostic.code = code
        errors.set(doc.uri, [diagnostic])
      })
    })
  )
}
