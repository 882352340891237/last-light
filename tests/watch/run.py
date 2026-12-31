"""Runs the watch program against the scripts in scenarios.py and compares what it does and draws with expected.txt.

  python3 tests/watch/run.py            check; pictures of screens that changed go to build/watch-tests
  python3 tests/watch/run.py rows       only the scenarios whose name contains "rows"
  python3 tests/watch/run.py --accept   write expected.txt again, after looking at the pictures
  python3 tests/watch/run.py --against FOLDER   also build the program in FOLDER (another copy of this project),
                                        so that each changed screen is saved beside how it looked there
"""
import argparse
import hashlib
import os
import shutil
import subprocess
import tempfile
from concurrent.futures import ThreadPoolExecutor

import harness
import scenarios

EXPECTED = harness.HERE + '/expected.txt'
OUTPUT = harness.ROOT + '/build/watch-tests'


def transcript(program, functions, is_app):
    """Runs one scenario, or several in turn on the same storage. Returns text lines and the pictures by name."""
    folder = tempfile.mkdtemp()
    lines, pictures = [], {}
    for function in functions:
        done, screens = harness.run(program, '\n'.join(function(is_app) + ['stop', '']), folder + '/saved')
        for line in done:
            if line.startswith('shot '):
                picture = screens.pop(0)
                name = line.split()[1] if len(functions) == 1 else function.__name__ + '-' + line.split()[1]
                pictures[name] = picture
                line = 'shot %s %s' % (name, hashlib.sha256(picture).hexdigest()[:12])
            lines.append(line)
    shutil.rmtree(folder)
    return lines, pictures


def run_all(folder, root, only):
    """Every scenario on the face and the app: {title: (lines, pictures)}."""
    jobs = {}
    with ThreadPoolExecutor() as pool:
        for is_app, version in enumerate(('face', 'app')):
            program = '%s/%s' % (folder, version)
            harness.build(program, is_app, root)
            for functions in [(scenario,) for scenario in scenarios.SCENARIOS] + scenarios.RESTARTS:
                title = version + ' ' + '+'.join(function.__name__ for function in functions)
                if only in title:
                    jobs[title] = pool.submit(transcript, program, functions, is_app)
        return {title: job.result() for title, job in jobs.items()}


def check_calculations(folder):
    """Runs calculations.c. Returns what it found wrong."""
    program = folder + '/calculations'
    harness.build(program, False, test=harness.HERE + '/calculations.c')
    done = subprocess.run([program], capture_output=True, text=True, check=False)
    failures = [line for line in done.stdout.splitlines() if line.startswith('FAIL')]
    return failures or (['FAIL calculations stopped with %d' % done.returncode] if done.returncode else [])


def check_pairs(title, pictures):
    """Pictures named aloneN and allN must be the same."""
    return ['PROBLEM: %s: %s differs' % (title, name) for name in pictures
            if name.startswith('alone') and pictures[name] != pictures[name.replace('alone', 'all')]]


def read_expected():
    expected, title = {}, None
    if os.path.exists(EXPECTED):
        with open(EXPECTED, encoding='utf8') as file:
            for line in file.read().splitlines():
                if line.startswith('== '):
                    title = line[3:]
                    expected[title] = []
                elif line:
                    expected[title].append(line)
    return expected


def first_difference(old, new):
    for number, (a, b) in enumerate(zip(old + [None], new + [None])):
        if a != b:
            return 'line %d: expected %s, got %s' % (number + 1, a, b)
    return 'one ends early'


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('only', nargs='?', default='')
    parser.add_argument('--accept', action='store_true')
    parser.add_argument('--against')
    options = parser.parse_args()
    folder = tempfile.mkdtemp()
    results = run_all(folder, harness.ROOT, options.only)
    expected = read_expected()
    problems = [title + ': ' + line for title, (lines, _) in results.items() for line in lines if line.startswith('PROBLEM')]
    changed = [title for title, (lines, _) in results.items() if lines != expected.get(title)]
    for title, (_, pictures) in results.items():
        problems += check_pairs(title, pictures)
    if options.accept:
        expected.update({title: lines for title, (lines, _) in results.items()})
        with open(EXPECTED, 'w', encoding='utf8') as file:
            for title, lines in expected.items():
                file.write('== %s\n%s\n\n' % (title, '\n'.join(lines)))
    elif changed:
        shutil.rmtree(OUTPUT, ignore_errors=True)
        os.makedirs(OUTPUT)
        os.makedirs(folder + '/before')
        before = run_all(folder + '/before', os.path.abspath(options.against), options.only) if options.against else {}
        saved = 0
        for title in changed:
            lines, pictures = results[title]
            old = expected.get(title, [])
            print('CHANGED %s, %s' % (title, first_difference(old, lines)))
            for line in lines:
                if line.startswith('shot ') and line not in old and saved < 200:
                    name = line.split()[1]
                    path = '%s/%s %s' % (OUTPUT, title, name)
                    harness.save_picture(pictures[name], path + '.png')
                    if title in before and name in before[title][1]:
                        harness.save_picture(before[title][1][name], path + ' before.png')
                    saved += 1
        print('%d pictures in build/watch-tests' % saved)
    if not options.only:
        problems += check_calculations(folder)
    shutil.rmtree(folder)
    print('\n'.join(problems[:20]))
    screens = sum(len(pictures) for _, pictures in results.values())
    print('watch: %d scenarios, %d screens, %s' % (len(results), screens, 'accepted' if options.accept else '%d changed' % len(changed)))
    raise SystemExit(1 if problems or changed and not options.accept else 0)


if __name__ == '__main__':
    main()
