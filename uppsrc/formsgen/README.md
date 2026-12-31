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
window, named after the file (`main_window.forms` gives `MainWindowForm` and the
class `WithMainWindowForm`), so several `.forms` files can live in one project.

- Drag from the toolbox onto the form: near an edge of an element splits it, in
  the middle adds a tab. Frames go to the nearest side of the window.
  Double-click in the toolbox adds at the selection.
- Drag an element to move it, drag a splitter bar to resize, Delete removes.
- Double-click a menu or toolbar to edit its items, a layout to open the layout
  designer. "Actions..." edits the handlers.
- Undo (Ctrl+Z), Redo (Ctrl+Shift+Z), "Preview" tries the form as a real window.
- Tabs: "Add page" and "Move page left/right". Right-click in the structure
  tree for "Move Up" / "Move Down": bars and frames (the order in which they
  take their space), tab pages and splitter panes.
- "Resizable" switches between a fixed frame and a splitter frame.
- "Show popup" tries a popup menu. Right-click on the form gives these commands.
- "Handlers" lists the actions of the form; bold means the handler is written.
  "..." opens it in the class derived from `With<Form>`, adding it first when it
  is missing (also from the right-click menu on the form and the menu editor).
  Sources are searched in the folder of the `.forms` file.
- Controls described by `.usc` files of the project appear in the toolbox and are
  drawn by their `Paint`. Include their header before the `.forms.h`.

Saving rewrites the `.forms.h`. The designer writes the `.forms` file in its own
formatting, so comments and blank lines are not kept (it asks first when there
are comments). Layout contents are drawn as in the layout designer, they are not
live widgets.
