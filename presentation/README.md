<!-- [AI-GENERATED: Claude Code] -->
# presentation/: parametric slide deck and talk script

One values file drives both outputs:

| File | What it is |
|---|---|
| `params.toml` | every name, number and list; `tentative = [...]` marks values that are not final |
| `slides.tex` | Beamer deck; values via `\param{section.key}` |
| `script.template.md` | talk script; values via `{{section.key}}`, `{{#members}}...{{/members}}` repeats per member |
| `build.py` | writes `build/params.tex`, `build/members.tex`, `build/script.md`, `build/slides.pdf` |

```bash
python3 build.py                                          # draft: tentative values orange with a dagger, "[?]" in the script
python3 build.py --model-report ../out/real1/report.json  # pull accuracy numbers from a training run
python3 build.py --set results.latency_ms=12 --set results.flash_kb=31.4
python3 build.py --final                                  # no tentative marks
```
An undefined key prints a warning and shows as a red `??key??` on the slide. `build.py` also prints the planned
talk length from `[timing]`. Needs Python 3.11+ and pdflatex (beamer, tikz, listings, booktabs).
<!-- [END AI-GENERATED] -->
