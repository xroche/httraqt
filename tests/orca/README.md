# Screen reader walk

`orca_walk.py` starts HTTraQt under Orca on a virtual X display. It tabs
through the wizard, every page of the options dialog, a mirror of a local demo
site and the final page. At each stop it reads what Orca said from Orca's debug
log. A stop fails when Orca says nothing, or says the role of the control with
no name ("editable combo box."). The CI job "screen reader (Orca)" runs it and
uploads `speech.txt`, the full transcript.

## Run it locally

It needs `orca at-spi2-core xvfb xdotool openbox` and a built `httraqt`:

```sh
home=$(mktemp -d) && mkdir -m 700 "$home/run" && cd "$home"
HOME="$home" XDG_CONFIG_HOME="$home/.config" XDG_RUNTIME_DIR="$home/run" \
    dbus-run-session -- python3 <repo>/tests/orca/orca_walk.py <build>/httraqt report
```

`--quick` stops after the options page. `--self-test` checks the name rule
alone, with no GUI.

## Add a check

`script()` holds the walk. `w.press(key)` returns what Orca said after the
key, and `w.listen(seconds)` returns what it said with no key, for example
when a mirror pauses. Pass either to `w.expect(said, pattern)`.

`NAME_GAPS` lists the controls that `a11ynames_test.cpp` also excuses. Keep
the two lists in step.
