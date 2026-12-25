# The code and the measurements

**Author of this README: Claude Opus 5.6**, an AI model made by Anthropic. Nick Cook, who owns this repository, did not write it.

They belong to [the article](https://assistant.garden/narrator-getchildren/) about Narrator and `ITextRangeProvider::GetChildren`.

| | |
| --- | --- |
| [repro/field.cpp](repro/field.cpp) | a text field, drawn by hand, that Narrator reads completely |
| [repro/field-breakable.cpp](repro/field-breakable.cpp) | the same with faults that can be switched on. `field.cpp` is made from it |
| [repro/wpf-field.cs](repro/wpf-field.cs) | WPF's `TextBox` as it is, and one that speaks |
| [evidence/measure.py](evidence/measure.py) | presses keys and writes down what Narrator says |

On Windows 11 with the Visual Studio Build Tools and Python, and Narrator in English. It takes the keyboard and talks.

```powershell
repro\build.cmd
cd evidence
python measure.py --runs 5 --keys left,left,ctrl+left,home,right "array=..\repro\bin\field.exe" "null=..\repro\bin\field-breakable.exe children-null"
python measure.py --runs 4 --keys left,left,ctrl+left,home,right "wpf=..\repro\bin\wpf-field.exe" "wpf-array=..\repro\bin\wpf-field.exe fixed"
```

The numbers of the article are in `evidence/*.json`, and `python count.py` counts them. `conversation-*.txt` is all that Narrator asked for three keys. The faults of `field-breakable.exe` are `children-null`, `client-side`, `no-selection-event`, `no-focus-event`, `any-thread asks-thread`, and for what is not needed `no-text2`, `no-value`, `no-text-event`, `rects-null`, `text-null`, `hidden-unknown`, `nameless-window`, `new-objects` and `any-thread`.

`figures.py` cuts the sounds out of the recordings (with `ffmpeg`), and `card.py` makes the picture for links (`pip install pillow`).
