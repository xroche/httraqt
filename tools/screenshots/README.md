# Documentation screenshots

`httraqt-shots` is the app with `shoot.cpp` in place of `main()`. It walks the
wizard on a demo site, opens each options tab, and saves one PNG per screen.
The names follow the other GUI sets, so the engine's `tools/doc-images.py` in
xroche/httrack can map them to `html/img/guide-qt-*.png` once it has a `qt`
column.

## Run it on CI

Run the **screenshots** workflow and download the `screenshots` artifact.
`engine` picks the httrack commit, branch or tag to build against:

```sh
gh workflow run screenshots.yml -R xroche/httraqt -f engine=<sha>
gh run download <run-id> -R xroche/httraqt -n screenshots -D shots
```

`BUILD.txt` names the HTTraQt and engine commits. A failed run uploads
`screenshots-partial` instead, with `FAILED.png` showing the screen it stopped on.
Never publish that set.

## Run it locally

Configure with `-DHTTRAQT_SCREENSHOTS=ON`, build the `httraqt-shots` target, and
link `lang/` and `help/` into the build folder. Then:

```sh
python3 tools/screenshots/serve.py 8099 &
HOME=$(mktemp -d) LC_ALL=C.UTF-8 QT_QPA_PLATFORM=offscreen \
    <build>/httraqt-shots shots http://127.0.0.1:8099/
```

The empty `HOME` gives default settings and an English UI. Local fonts change
the sizes, so publish only the CI set.

## Rules the walk depends on

- The walk stops with `FAILED.png` on a dialog it did not open, on a step
  that waits over 2 minutes, or on a failed mirror.
- The progress shot is taken 5 seconds into the crawl. `serve.py` takes 1 second
  per page, so the crawl lasts longer than that.
- `optionTabs` in `shoot.cpp` lists the options tabs by their English names, and
  the walk fails when the dialog's tabs differ. A new tab also needs a row in
  `SCREENS` in `doc-images.py`.
