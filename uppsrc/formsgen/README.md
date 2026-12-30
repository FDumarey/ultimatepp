# formsgen (forms designer, phase 1)

`formsgen app.forms` writes `app.forms.h` next to the source.
`formsgen --check app.forms` exits 1 when that header is out of date.

Build: `./umk ./uppsrc formsgen CLANG -brs ./formsgen`

In your program, include the layouts first, then the generated header:

    #define LAYOUTFILE <MyApp/app.lay>
    #include <CtrlCore/lay.h>
    #include "app.forms.h"

Derive from `With<FormName><TopWindow>` and override the action methods.
See `examples/FormsDemo`; tests are in `autotest/FormDes`.

## In TheIDE

Opening a `.forms` file shows the toolbox, the structure tree, the window and
the properties of the selected element. An empty `.forms` file starts with one
window.

- Drag from the toolbox onto the form: near an edge of an element splits it, in
  the middle adds a tab. Frames go to the nearest side of the window.
  Double-click in the toolbox adds at the selection.
- Drag an element to move it, drag a splitter bar to resize, Delete removes.
- Double-click a menu or toolbar to edit its items, a layout to open the layout
  designer. "Actions..." edits the handlers.
- Undo (Ctrl+Z), Redo (Ctrl+Shift+Z), "Preview" tries the form as a real window.

Saving rewrites the `.forms.h`. The designer writes the `.forms` file in its own
formatting, so comments and blank lines are not kept (it asks first when there
are comments). Layout contents are drawn as in the layout designer, they are not
live widgets.
