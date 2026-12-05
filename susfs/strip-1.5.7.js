#!/usr/bin/env node
/*
 * Remove the in-tree SUSFS v1.5.x integration from a kernel tree so that SUSFS v2.4.0
 * can be installed on top of it.
 *
 * - deletes the 1.5.x kernel-side files
 * - removes the fs/Makefile hook
 * - removes every `#ifdef CONFIG_KSU_SUSFS...` block from .c/.h files
 *   (keeps the `#else` branch when a block has one, because that is the original code)
 * - drops the kallsyms "hide ksu/susfs symbols" snippet that was added unguarded
 *
 * usage: node strip-1.5.7.js <kernel-tree>
 */
const fs = require('fs');
const path = require('path');

const root = process.argv[2];
if (!root || !fs.existsSync(root)) {
  console.error('usage: node strip-1.5.7.js <kernel-tree>');
  process.exit(1);
}

const GUARD = /^\s*#\s*(ifdef|ifndef|if)\s+.*CONFIG_KSU_SUSFS/;
const ANY_IF = /^\s*#\s*(ifdef|ifndef|if)\b/;
const ENDIF = /^\s*#\s*endif\b/;
const ELSE = /^\s*#\s*else\b/;

let files = 0;
let removedLines = 0;

function stripFile(p) {
  const lines = fs.readFileSync(p, 'utf8').split('\n');
  const out = [];
  let removed = 0;
  for (let i = 0; i < lines.length; i++) {
    if (!GUARD.test(lines[i])) { out.push(lines[i]); continue; }
    let depth = 1;
    let elseAt = -1;
    const body = [];
    let j = i + 1;
    for (; j < lines.length; j++) {
      const x = lines[j];
      if (ANY_IF.test(x)) depth++;
      else if (ENDIF.test(x)) { depth--; if (depth === 0) break; }
      else if (ELSE.test(x) && depth === 1) elseAt = body.length;
      body.push(x);
    }
    if (elseAt >= 0) out.push(...body.slice(elseAt + 1));
    removed += j - i + 1;
    i = j;
  }
  if (removed) {
    fs.writeFileSync(p, out.join('\n'));
    files++;
    removedLines += removed;
  }
}

function walk(dir) {
  for (const e of fs.readdirSync(dir, { withFileTypes: true })) {
    if (e.name === '.git' || e.name === 'out' || e.name === 'kernelsu') continue;
    if (e.isSymbolicLink()) continue;
    const p = path.join(dir, e.name);
    if (e.isDirectory()) walk(p);
    else if (/\.(c|h)$/.test(e.name)) stripFile(p);
  }
}

// 1. drop the 1.5.x susfs sources / headers
for (const f of ['fs/susfs.c', 'include/linux/susfs.h', 'include/linux/susfs_def.h']) {
  const p = path.join(root, f);
  if (fs.existsSync(p)) { fs.unlinkSync(p); console.log('removed ' + f); }
}

// 2. fs/Makefile hook
const mk = path.join(root, 'fs/Makefile');
if (fs.existsSync(mk)) {
  const txt = fs.readFileSync(mk, 'utf8')
    .split('\n')
    .filter(l => !/obj-\$\(CONFIG_KSU_SUSFS\)\s*\+=\s*susfs\.o/.test(l))
    .filter(l => !/CFLAGS_susfs\.o\s*\+=/.test(l))
    .filter(l => !/susfs: kernel_read\(\) changed signature/.test(l))
    .filter(l => !/Detect by signature, not by version/.test(l))
    .filter(l => !/^ifeq \(\$\(shell grep -q "ssize_t kernel_read"/.test(l))
    .join('\n');
  fs.writeFileSync(mk, txt);
  console.log('cleaned fs/Makefile');
}

// 3. strip guarded blocks everywhere
walk(root);
console.log(`stripped ${removedLines} lines from ${files} files`);

// 4. unguarded kallsyms snippet from the 1.5.x integration
const kp = path.join(root, 'kernel/kallsyms.c');
if (fs.existsSync(kp)) {
  let t = fs.readFileSync(kp, 'utf8');
  const snippet = /\s*if \(strstr\(iter->name, "ksu_"\) \|\| !strncmp\(iter->name, "susfs_", 6\) \|\| !strncmp\(iter->name, "ksud", 4\)\) \{\s*\n\s*return 0;\s*\n\s*\}\n/;
  if (snippet.test(t)) { t = t.replace(snippet, '\n'); fs.writeFileSync(kp, t); console.log('cleaned kernel/kallsyms.c'); }
}

// 5. report leftovers
let left = 0;
function check(dir) {
  for (const e of fs.readdirSync(dir, { withFileTypes: true })) {
    if (e.name === '.git' || e.name === 'out' || e.name === 'kernelsu') continue;
    if (e.isSymbolicLink()) continue;
    const p = path.join(dir, e.name);
    if (e.isDirectory()) check(p);
    else if (/\.(c|h)$/.test(e.name)) {
      const txt = fs.readFileSync(p, 'utf8');
      if (/INODE_STATE_SUS_PATH|TASK_STRUCT_NON_ROOT_USER_APP_PROC|susfs_task_state/.test(txt)) {
        console.log('LEFT: ' + path.relative(root, p));
        left++;
      }
    }
  }
}
check(root);
console.log('leftover files: ' + left);
// 6. drop the SukiSU-Ultra devpts hook, Nova ships ksu_handle_devpts only as dead code
const pty = path.join(root, 'drivers/tty/pty.c');
if (fs.existsSync(pty)) {
  let t = fs.readFileSync(pty, 'utf8');
  const before = t;
  t = t.replace(/#ifdef CONFIG_KSU\r?\n\s*extern int ksu_handle_devpts\(struct inode\s*\*\);\r?\n#endif\r?\n/, '');
  t = t.replace(/#ifdef CONFIG_KSU\r?\n\s*ksu_handle_devpts\([^\n]*\);\r?\n#endif\r?\n/, '');
  if (t !== before) { fs.writeFileSync(pty, t); console.log('cleaned drivers/tty/pty.c (ksu_handle_devpts)'); }
}
