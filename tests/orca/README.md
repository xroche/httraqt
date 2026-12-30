# Screen reader walk

`orca_walk.py` starts HTTraQt under Orca on a virtual X display. It tabs
through the wizard, every page of the options dialog, a mirror of a local demo
site and the final page. At each stop it reads what Orca said from Orca's debug
log. A focus stop fails when Orca says nothing, when the control has no
accessible name, or when Orca says only its role ("editable combo box."). The CI job "screen reader (Orca)" runs it and
uploads `speech.txt`, the full transcript.

## Run it locally

It needs `orca at-spi2-core xvfb xdotool openbox` and a built `httraqt`:

```sh
home=$(mktemp -d) && mkdir -m 700 "$home/run" && cd "$home"
HOME="$home" XDG_CONFIG_HOME="$home/.config" XDG_RUNTIME_DIR="$home/run" \
    dbus-run-session -- python3 <repo>/tests/orca/orca_walk.py <build>/httraqt report
```

`--quick` stops after the options page. `--self-test` checks the no-name test
with no GUI.

## Add a check

`script()` holds the walk, and `w.press(key)` returns what Orca said after the
key.

`NAME_GAPS` holds the roles of unnamed controls that `a11ynames_test.cpp`
excuses in `nameGaps`. Add a gap there first, then here. The walk fails when
no unnamed control has a gap's role, so remove the gap once it is fixed.
