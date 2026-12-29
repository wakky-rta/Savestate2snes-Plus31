# SPDX-License-Identifier: GPL-3.0-or-later
"""Publish the tested artifacts, never overwriting an existing release or tag."""
import hashlib
import json
import os
from pathlib import Path
import subprocess

REPO = 'wakky-rta/Savestate2snes-Plus31'
TAG = 'v0.5.2'
TITLE = 'Savestate2snes Plus31 ' + TAG
FILES = ['Savestate2snes-Plus31-v0.5.2-win64.zip', 'Qt-5.15.2-sources.zip', 'SHA256SUMS.txt']
NOTES = Path('.github/release/release.md')


def check(value, message):
    if not value:
        raise RuntimeError(message)


def api(path, data=None):
    args = ['gh', 'api', 'repos/' + REPO + '/' + path]
    if data is None:
        return json.loads(subprocess.check_output(args))
    return json.loads(subprocess.check_output(args + ['--method', 'PATCH', '--input', '-'],
                                             input=json.dumps(data).encode('utf-8')))


def verify(release, draft, commit, files):
    check(release['draft'] is draft and release['prerelease'] is True, 'Release status mismatch')
    check(release['name'] == TITLE and release['tag_name'] == TAG, 'Release name or tag mismatch')
    check(release['body'].replace('\r\n', '\n').strip() == NOTES.read_text(encoding='utf-8').strip(),
          'Release notes mismatch')
    if draft:
        check(release['target_commitish'] == commit, 'Commit mismatch')
    check(len(release['assets']) == len(files), 'Unexpected number of assets')
    remote = {}
    for asset in release['assets']:
        check(asset['state'] == 'uploaded', 'Upload incomplete')
        remote[asset['name']] = (asset['size'], asset['digest'])
    check(remote == files, 'Release asset size or SHA-256 mismatch')
    for name, (size, sha) in remote.items():
        print(name, size, sha)


def main():
    commit = os.environ['GITHUB_SHA']
    check(os.environ['GITHUB_REPOSITORY'] == REPO and os.environ['GITHUB_REF'] == 'refs/heads/main',
          'Unexpected repository or branch')
    paths = [Path('dist') / f for f in FILES]
    local = {p.name: (p.stat().st_size, 'sha256:' + hashlib.sha256(p.read_bytes()).hexdigest())
             for p in paths}
    check(not api('git/matching-refs/tags/' + TAG), 'A matching tag exists')
    check(not any(r['tag_name'] == TAG for r in api('releases?per_page=100')), 'Release exists')
    check(api('git/ref/heads/main')['object']['sha'] == commit, 'main has changed')
    subprocess.run(['gh', 'release', 'create', TAG, '--repo', REPO, '--target', commit,
                    '--draft', '--prerelease', '--latest=false', '--title', TITLE,
                    '--notes-file', str(NOTES), *map(str, paths)], check=True)
    drafts = [r for r in api('releases?per_page=100') if r['tag_name'] == TAG and r['draft']]
    check(len(drafts) == 1, 'Expected one draft')
    endpoint = 'releases/' + str(drafts[0]['id'])
    verify(api(endpoint), True, commit, local)
    check(api('git/ref/heads/main')['object']['sha'] == commit, 'main has changed')
    check(not api('git/matching-refs/tags/' + TAG), 'A matching tag appeared')
    published = api(endpoint, dict(draft=False, prerelease=True, make_latest='false'))
    verify(published, False, commit, local)
    check(api('commits/' + TAG)['sha'] == commit, 'Unexpected tag target')
    print('Verified public pre-release', published['html_url'])


if __name__ == '__main__':
    main()
