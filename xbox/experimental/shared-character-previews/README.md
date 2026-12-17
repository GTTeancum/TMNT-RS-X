# Share character-preview sheets across palette rows

Experimental source patch; not applied to this branch. Preview palette rows
keep independent animation state and colors while sharing one decoded backing
per character preview. Incomplete decodes use the original per-row fallback.
All preview views are released before their backing data.

## Source-only regression

From a TMNT-RS-X checkout that contains the pinned base and this checkpoint, run
on Linux with Git, GNU patch, Bash and a C compiler with ASan/UBSan:

```bash
experiment="$PWD/xbox/experimental/shared-character-previews"
test_dir=$(mktemp -d)
git archive a0b754561b2b6359cf25a19d13eb178efc56a2dc source include xbox \
  | tar -x -C "$test_dir"
mkdir "$test_dir/stage"
mv "$test_dir/source" "$test_dir/include" "$test_dir/stage/"
patch --fuzz=0 -p1 -d "$test_dir/stage" < "$experiment/frontend-preview.patch"
cp -R "$experiment/tests" "$test_dir/"
(cd "$test_dir" && bash tests/run-preview-host.sh "$test_dir")
```

The tests generate their own fixtures. They verify preview pixels, animations,
fallbacks, allocation failures and repeated teardown. Peak tracked heap for
the three-palette fixture dropped from 112,425 to 37,475 bytes. The fresh-save
asset inventory estimates 2.58 MiB less character-select memory after added
static data. This is not a measured Xbox memory reduction, live timing, or an
in-match improvement.
