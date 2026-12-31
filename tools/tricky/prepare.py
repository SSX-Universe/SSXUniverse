#!/usr/bin/env python3
"""Build the SSX Tricky game source tree the game module compiles, from the upstream decomp.

The decomp (https://github.com/GlitcherOG/SSXTrickyDecomp) is the source of truth for the game's code. It lives in a
local clone at upstream/tricky, which is never pushed with this repository (see .gitignore). This script turns the
commit pinned in games/tricky/decomp/upstream.lock into a compilable tree in the build folder:

  1. export   the pinned commit's files from the clone's git objects (not its working tree, so local edits and
              Windows' case-insensitive checkout do not matter; paths that differ only in case keep the one the
              splat config names),
  2. convert  the matching decomp into plain C++ (convert_decomp.py: the SKIP_ASM side of every function),
  3. commit   the result as "base" in a git repository inside the output folder,
  4. patch    games/tricky/decomp/port.patch on top (the native port's changes; a three-way apply only when a plain
              one fails),
  5. list     the translation units (gen_sources.py writes sources.cmake).

Nothing is read from the game: the tree builds from the decomp's source and port.patch alone. The few variables the
decomp names but doesn't define yet are defined in port.patch, in blocks marked "PORT: data the decomp names by
address"; once the decomp defines one, its line there goes.

usage:
  prepare.py --out <dir> [--upstream upstream/tricky] [--force]
  prepare.py --out <dir> --save-patch      write the tree's changes to port.patch; done before each commit

The prepared tree (<out>/game) is the working copy of the port: edits are made there and kept from build to build.
port.patch is written from it before a commit and applied only when the tree is made: when there is none yet, when
the pinned upstream commit or the generators change, or with --force (to take a pulled port.patch; the build
warns when port.patch differs from the tree's).

A new port.patch (or generator) is applied in <out>/game.new and synced into <out>/game file by file: files whose
contents did not change keep their times, so the build recompiles only what the change touched. The upstream
export and conversion (<out>/upstream, <out>/base) are redone only when the pinned commit or the converter changes.

To move to a newer decomp: save the tree first (--save-patch), fetch in upstream/tricky, put the new commit in
upstream.lock and build. If the patch reports conflicts, <out>/game is left as it was: fix them in <out>/game.new
(git status there), run --save-patch --tree game.new, then prepare.py --force.
"""
import argparse
import hashlib
import io
import os
import re
import shutil
import subprocess
import sys
import time
import tarfile

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
DECOMP_DIR = os.path.join(REPO, 'games', 'tricky', 'decomp')
LOCK = os.path.join(DECOMP_DIR, 'upstream.lock')
PATCH = os.path.join(DECOMP_DIR, 'port.patch')
EXCLUDED = os.path.join(DECOMP_DIR, 'excluded_units.cmake')
DEFAULT_UPSTREAM = os.path.join(REPO, 'upstream', 'tricky')



def run(cmd, cwd=None, check=True, quiet=False):
    r = subprocess.run(cmd, cwd=cwd, capture_output=True, text=True, encoding='utf-8', errors='replace')
    if check and r.returncode != 0:
        sys.stderr.write(r.stdout + r.stderr)
        raise SystemExit(f'failed: {" ".join(cmd)}')
    if not quiet and r.stdout.strip():
        print(r.stdout.rstrip())
    return r


def git(args, cwd, **kw):
    return run(['git', '-c', 'core.autocrlf=false', '-c', 'core.safecrlf=false'] + args, cwd=cwd, **kw)


def pinned_commit():
    for line in open(LOCK, encoding='utf-8'):
        line = line.split('#')[0].strip()
        if line.startswith('commit'):
            return line.split('=', 1)[1].strip()
    raise SystemExit(f'no commit in {LOCK}')


def export_upstream(upstream, commit, dest):
    """The commit's files, from git objects. Case-colliding paths keep the one the splat config names."""
    if git(['cat-file', '-e', commit + '^{commit}'], upstream, check=False).returncode != 0:
        raise SystemExit(f'{upstream} does not have commit {commit}: run "git fetch" there first')
    # CRLF text, as a Windows checkout has it: port.patch was made against a conversion of one (convert_decomp.py
    # collapses blank-line runs only where they are LF, so the line endings change its output). The converted tree
    # is turned to LF afterwards (to_lf).
    data = subprocess.run(['git', '-c', 'core.autocrlf=true', 'archive', '--format=tar', commit], cwd=upstream,
                          capture_output=True, check=True).stdout
    tar = tarfile.open(fileobj=io.BytesIO(data))
    members = [m for m in tar.getmembers() if m.isfile()]
    config = ''
    for m in members:
        if m.name == 'config/us/ssxdvd.yaml':
            config = tar.extractfile(m).read().decode('utf-8', 'replace')
    by_folded = {}
    for m in members:
        by_folded.setdefault(m.name.lower(), []).append(m)
    if os.path.exists(dest):
        shutil.rmtree(dest)
    for folded, group in by_folded.items():
        m = group[0]
        if len(group) > 1:
            # Prefer the spelling the splat config uses for the unit, else the bigger file.
            named = [g for g in group if os.path.splitext(g.name)[0].split('src/', 1)[-1] in config]
            m = named[0] if named else max(group, key=lambda g: g.size)
            print(f'  case collision: kept {m.name}, skipped ' + ', '.join(g.name for g in group if g is not m))
        path = os.path.join(dest, *m.name.split('/'))
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, 'wb') as f:
            f.write(tar.extractfile(m).read())


def to_lf(root):
    for d, _, files in os.walk(root):
        for name in files:
            p = os.path.join(d, name)
            b = open(p, 'rb').read()
            if b'\r\n' in b:  # some doubled, as \r\r\n
                with open(p, 'wb') as f:
                    f.write(re.sub(rb'\r+\n', b'\n', b))


def file_hash(*paths):
    h = hashlib.sha1()
    for p in paths:
        if p and os.path.exists(p):
            h.update(open(p, 'rb').read())
        h.update(b'\0')
    return h.hexdigest()


# --- steps ------------------------------------------------------------------------------------------------

def stamp_lines(args, commit):
    """What the prepared tree depends on: [upstream commit, tools and unit lists]. port.patch is not part of it: the
    tree is the working copy of the port, and port.patch is written from it (--save-patch) before a commit; it is
    applied only when the tree is made (no tree yet, a new upstream commit or tool, --force)."""
    # prepare.py itself is left out: how it builds the tree doesn't change what the tree is.
    tools = [os.path.join(HERE, n) for n in ('convert_decomp.py', 'gen_sources.py')]
    return [commit, file_hash(EXCLUDED, *tools)]


def sync_tree(new, game):
    """Makes game a copy of new, writing only the files whose contents differ, so that files the change did not
    touch keep their times and the build recompiles only what changed. The git repository is replaced whole."""
    keep = set()
    for d, dirs, files in os.walk(new):
        if '.git' in dirs:
            dirs.remove('.git')
        for name in files:
            src = os.path.join(d, name)
            rel = os.path.relpath(src, new)
            keep.add(os.path.normcase(rel))
            dst = os.path.join(game, rel)
            data = open(src, 'rb').read()
            if os.path.exists(dst) and open(dst, 'rb').read() == data:
                continue
            os.makedirs(os.path.dirname(dst), exist_ok=True)
            with open(dst, 'wb') as f:
                f.write(data)
    if os.path.exists(game):
        for d, dirs, files in os.walk(game):
            if '.git' in dirs:
                dirs.remove('.git')
            for name in files:
                p = os.path.join(d, name)
                if os.path.normcase(os.path.relpath(p, game)) not in keep:
                    os.remove(p)
    git_dir = os.path.join(game, '.git')
    if os.path.exists(git_dir):
        shutil.rmtree(git_dir, onerror=lambda f, p, e: (os.chmod(p, 0o666), f(p)))
    os.makedirs(game, exist_ok=True)
    shutil.move(os.path.join(new, '.git'), git_dir)


def rmtree(path):
    if os.path.exists(path):
        shutil.rmtree(path, onerror=lambda f, p, e: (os.chmod(p, 0o666), f(p)))


def has_edits(game):
    """Whether the tree differs from what was prepared (sources.cmake is written after its commit). Edits kept with
    --save-patch count too: whether a newer port.patch has them can't be told here."""
    r = git(['status', '--porcelain'], game, check=False, quiet=True)
    return r.returncode != 0 or any(line[3:] != 'sources.cmake' for line in r.stdout.splitlines())


def keep_edits(out, game):
    """Writes what the tree has over the state it was prepared in to a patch beside it, before the tree is replaced: a new
    commit, tool or list of units prepares it again, and edits not saved with --save-patch would be gone."""
    if not os.path.isdir(os.path.join(game, '.git')) or not has_edits(game):
        return
    git(['add', '-A', '-N'], game, check=False)
    r = subprocess.run(['git', '-c', 'core.autocrlf=false', 'diff', '--binary', 'HEAD', '--', '.', ':!sources.cmake'],
                       cwd=game, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
    if r.returncode != 0:
        raise SystemExit(f'could not keep the edits in {game}, so it is left as it is: save them with --save-patch')
    path = os.path.join(out, time.strftime('edits-%Y%m%d-%H%M%S.patch'))
    with open(path, 'wb') as f:
        f.write(r.stdout)
    print(f'warning: the tree had edits since it was prepared; those not in port.patch are only in {path} now')


def prepare(args):
    out = os.path.abspath(args.out)
    upstream = os.path.abspath(args.upstream)
    commit = args.commit or pinned_commit()
    stamp_path = os.path.join(out, 'prepared.stamp')
    stamp = '\n'.join(stamp_lines(args, commit))
    patch_stamp_path = os.path.join(out, 'patch.stamp')
    prepared = not args.force and os.path.exists(stamp_path) and open(stamp_path).read() == stamp
    new_patch = os.path.exists(patch_stamp_path) and open(patch_stamp_path).read() != file_hash(args.patch)
    if prepared and new_patch and not has_edits(os.path.join(out, 'game')):
        print('port.patch has changed, and the tree has no edits of its own: preparing it again')
        prepared = False
    if prepared:
        if new_patch:
            print(f'warning: port.patch is not the one the SSX Tricky tree was made from or last saved to (pulled?). '
                  f'The tree in {os.path.join(out, "game")} is kept; run prepare.py --force to rebuild it from '
                  'port.patch (edits not saved with --save-patch are lost), or --save-patch to keep the tree\'s.')
        else:
            print(f'tricky sources up to date ({commit[:9]})')
        return 0
    os.makedirs(out, exist_ok=True)
    src = os.path.join(out, 'upstream')
    game = os.path.join(out, 'game')
    base = os.path.join(out, 'base')
    staging = os.path.join(out, 'game.new')

    # The exported and converted upstream depends only on the commit and the converter: kept while they stay the
    # same, so a new port.patch (or generator) costs an apply, not a re-export.
    base_stamp_path = os.path.join(out, 'base.stamp')
    base_stamp = '\n'.join([commit, file_hash(os.path.join(HERE, 'convert_decomp.py'))])
    if (args.force or not os.path.isdir(src) or not os.path.isdir(base) or not os.path.exists(base_stamp_path)
            or open(base_stamp_path).read() != base_stamp):
        print(f'exporting upstream {commit[:9]}')
        export_upstream(upstream, commit, src)
        print('converting')
        rmtree(base)
        run([sys.executable, '-I', os.path.join(HERE, 'convert_decomp.py'), src, base])
        to_lf(base)
        with open(base_stamp_path, 'w') as f:
            f.write(base_stamp)
    else:
        print(f'upstream {commit[:9]} already converted')

    # The tree is built aside and then synced into game (sync_tree), so a failed apply leaves game as it was and
    # the build recompiles only the files that changed.
    rmtree(staging)
    shutil.copytree(base, staging)
    git(['init', '-q'], staging)
    git(['config', 'core.ignorecase', 'false'], staging)
    git(['config', 'maintenance.auto', 'false'], staging)  # it runs on in the background, and .git is moved below
    git(['add', '-A'], staging)
    git(['-c', 'user.name=prepare', '-c', 'user.email=prepare@localhost', 'commit', '-qm',
         f'base: upstream {commit}'], staging)

    print('applying port.patch')
    # A plain apply first (seconds); the three-way apply, which looks every file's original up in git's objects
    # (minutes for the whole patch), only when the plain one fails, to merge into a changed upstream.
    r = git(['apply', '--allow-empty', '--whitespace=nowarn', args.patch], staging, check=False)
    if r.returncode != 0:
        print('  the plain apply failed; trying a three-way apply')
        r = git(['apply', '--3way', '--whitespace=nowarn', args.patch], staging, check=False)
    if r.returncode != 0:
        sys.stderr.write(r.stdout + r.stderr)
        raise SystemExit(f'port.patch did not apply cleanly ({game} is unchanged): resolve the conflicts in '
                         f'{staging} (git status there), then run prepare.py --out {out} --save-patch '
                         '--tree game.new and build again')
    git(['add', '-A'], staging)
    git(['-c', 'user.name=prepare', '-c', 'user.email=prepare@localhost', 'commit', '--allow-empty', '-qm', 'port.patch'], staging)

    run([sys.executable, '-I', os.path.join(HERE, 'gen_sources.py'), src, staging])

    print('updating', game)
    keep_edits(out, game)
    sync_tree(staging, game)
    rmtree(staging)
    with open(stamp_path, 'w') as f:
        f.write(stamp)
    with open(patch_stamp_path, 'w') as f:
        f.write(file_hash(args.patch))
    print(f'tricky sources ready in {game}')
    return 0


def save_patch(args):
    """port.patch from the tree in <out>/game: its changes from base."""
    out = os.path.abspath(args.out)
    game, base = os.path.join(out, args.tree), os.path.join(out, 'base')
    if not os.path.isdir(game):
        raise SystemExit(f'no tree at {game}')
    scratch = os.path.join(out, 'save-patch')
    if os.path.exists(scratch):
        shutil.rmtree(scratch)
    shutil.copytree(game, scratch, ignore=shutil.ignore_patterns('.git', 'sources.cmake'))
    to_lf(scratch)  # an editor may have left Windows' line endings, which made a patch that didn't apply
    # The file's end keeps the base's blank lines, so the patch has no hunks that only move them.
    for d, _, files in os.walk(scratch):
        for name in files:
            p = os.path.join(d, name)
            b = os.path.join(base, os.path.relpath(p, scratch))
            if not os.path.exists(b):
                continue
            text, old = open(p, 'rb').read(), open(b, 'rb').read()
            body, old_body = text.rstrip(b'\n'), old.rstrip(b'\n')
            if text != old and body.endswith(old_body[-200:]) and len(text) - len(body) != len(old) - len(old_body):
                with open(p, 'wb') as f:
                    f.write(body + old[len(old_body):])
    r = git(['-c', 'core.quotepath=false', 'diff', '--no-index', '--no-renames', '--src-prefix=a/',
             '--dst-prefix=b/', 'base', 'save-patch'], out, check=False, quiet=True)
    if r.returncode not in (0, 1):
        sys.stderr.write(r.stderr)
        raise SystemExit('git diff failed')
    lines = []
    for line in r.stdout.splitlines(keepends=True):
        if line.startswith(('diff --git ', '--- ', '+++ ')):
            # New and deleted files name the other folder too: both prefixes go.
            line = re.sub(r'\b([ab])/(?:base|save-patch)/', r'\1/', line)
        lines.append(line)
    with open(args.patch, 'w', encoding='utf-8', newline='') as f:
        f.writelines(lines)
    shutil.rmtree(scratch)
    print(f'wrote {os.path.relpath(os.path.abspath(args.patch), REPO)} ({sum(1 for l in lines if l.startswith("diff --git"))} files)')
    # The tree and port.patch agree again (the build's pulled-patch warning goes quiet).
    if args.tree == 'game':
        with open(os.path.join(out, 'patch.stamp'), 'w') as f:
            f.write(file_hash(args.patch))
    return 0


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--out', required=True)
    ap.add_argument('--upstream', default=DEFAULT_UPSTREAM)
    ap.add_argument('--commit', help='prepare this decomp commit instead of the pinned one (to try a newer one in '
                    'another --out before changing upstream.lock)')
    ap.add_argument('--patch', default=PATCH, help='the port patch to apply or write (default games/tricky/decomp/port.patch)')
    ap.add_argument('--force', action='store_true')
    ap.add_argument('--save-patch', action='store_true')
    ap.add_argument('--tree', default='game', help='the folder in --out that --save-patch reads (default game)')
    args = ap.parse_args()
    args.patch = os.path.abspath(args.patch)
    if args.save_patch:
        return save_patch(args)
    return prepare(args)


if __name__ == '__main__':
    sys.exit(main())
