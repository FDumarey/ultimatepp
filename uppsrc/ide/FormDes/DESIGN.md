# Forms designer for TheIDE: design specification

Status: proposal for discussion, January 2027. Branch `forms-designer` of
`github.com/FDumarey/ultimatepp`, based on `master` at `3596fbd4a`.

## Contents

1. [Goal and principles](#1-goal-and-principles)
2. [Architecture](#2-architecture)
3. [Capabilities](#3-capabilities)
4. [The `.forms` file format](#4-the-forms-file-format)
5. [Generated code](#5-generated-code)
6. [Integration with TheIDE](#6-integration-with-theide)
7. [Internal design](#7-internal-design)
8. [New files](#8-new-files)
9. [Changes to existing TheIDE files](#9-changes-to-existing-theide-files)
10. [Building and testing](#10-building-and-testing)
11. [Limitations and open points](#11-limitations-and-open-points)

## 1. Goal and principles

The layout designer describes what is inside a dialog. It does not describe the
rest of a window: menus, toolbars, status bar, frames, splitters and tabs. The
forms designer adds that level. A **form** is a complete window, drawn in TheIDE
and turned into C++.

- **Layouts are reused, not replaced.** A form places layouts from `.lay` files;
  they are still edited in the layout designer.
- **Text file plus generated header.** The `.forms` file is the source. The
  designer and the command line tool write `<name>.forms.h` from it.
- **Same pattern as layouts.** The header defines `template <class T> struct
  With<Form> : T`. Your class derives from it.
- **Handlers are virtual methods.** Regenerating the header never touches your
  code.
- **U++ ownership rules.** The new code has no `new` or `delete`; it uses
  `One`, `Array` and `pick`. Raw pointers are non-owning references. The one
  hand-over of ownership is `One<>::Detach()`, where TheIDE takes the designer.
- **Small footprint in TheIDE.** Five existing source files change, by 84 added
  lines and no removed lines. Apart from that, the help gets one new topic.

## 2. Architecture

    .lay files ----------------------------+
                                           v
    app.forms --> ide/FormDes --> app.forms.h --> your application
                  (Core only)          ^
                       ^               |
                       |          formsgen (command line)
              ide/FormsDesigner
              (CtrlLib, ide/Common, ide/LayDes)
                       ^
                       | registration and four events
                      ide

| Package | Depends on | Role |
|---|---|---|
| `uppsrc/ide/FormDes` | `Core` | Model, parser, writer, code generator, editing operations, handler search |
| `uppsrc/ide/FormsDesigner` | `CtrlLib`, `ide/Common`, `ide/LayDes`, `ide/FormDes` | The designer |
| `uppsrc/formsgen` | `Core`, `ide/FormDes` | Command line generator |

`FormDes` has no GUI dependency, so it can be tested and used from scripts.

`FormsDesigner` does not know the `Ide` class. What it needs from TheIDE goes
through four global events that `ide/main.cpp` fills in (see section 6). It does
use the icons of `ide/ide.iml`, so it is meant to be linked as part of TheIDE.

## 3. Capabilities

### What a form can contain

| Element | Notes |
|---|---|
| Window | Base `TopWindow`, `ParentCtrl` or `StaticRect`. Title, size, sizeable, zoomable (`TopWindow` only) |
| Actions | Handler name, text, image, key, help. Shared by menus, toolbars and popups |
| Menu bar | One per form, with submenus and separators |
| Toolbars | Items must have an image; no submenus |
| Status bar | |
| Popup menus | Generates `Show_<name>()` |
| Frames | Fixed, or resizable (`SplitterFrame`), on any side |
| Splitters | Horizontal or vertical, nested, any number of panes |
| Tabs | One element per page |
| Layouts | Any `LAYOUT` from a referenced `.lay` file |
| Controls | Any control class, including your own |

A `.forms` file can hold several forms.

### What the designer does

The window is split into three columns: **Toolbox** above **Structure**, the
form at its real size, and **Properties** above **Handlers**.

- Drag from the toolbox onto the form. Near an edge of an element, a drop splits
  it; in the middle it adds a tab. Frames go to the nearest side of the window.
  A double-click in the toolbox adds at the selection.
- Drag an element to move it, drag a splitter bar to resize, `Delete` removes.
- Properties are shown as in the layout designer: type and name on top, one row
  per property.
- Right-click in the structure tree: **Move Up** / **Move Down** for bars and
  frames (the order in which they take their space), tab pages and splitter
  panes.
- Right-click on the form: edit items, go to handler, add or move tab pages,
  edit layout, show popup, delete.
- Double-click a menu bar or toolbar to edit its items, or a layout to open it
  in the layout designer.
- Toolbar: Preview, Undo, Redo, Delete, Actions, New form, Remove form, Reload.
- **Handlers** lists the actions of the form. Bold means the handler is written.
  The `...` button opens it, adding it first if it is missing.
- **Preview** runs the form as a real window.

Keys: `Ctrl+Z` undo, `Ctrl+Shift+Z` redo, `Delete` remove.

### Naming

A new, empty `.forms` file gets one window named after the file, so that several
`.forms` files can be used in one program:

| File | Form | Class template |
|---|---|---|
| `test.forms` | `TestForm` | `WithTestForm` |
| `main_window.forms` | `MainWindowForm` | `WithMainWindowForm` |
| `LoginForm.forms` | `LoginForm` | `WithLoginForm` |

"New form" in the same file adds `TestForm2`, `TestForm3`, and so on. Renaming
a file does not rename its forms.

## 4. The `.forms` file format

A UTF-8 text file (a byte order mark is accepted), read with `CParser`.

    forms 1;
    layouts "app.lay";

    form MainForm : TopWindow {
        title "Forms demo";
        size 800, 500;
        sizeable;

        action OnFileOpen { text "&Open..."; image CtrlImg::open; key K_CTRL_O; help "Open a file"; }
        action OnExit     { text "E&xit"; }

        menubar menu {
            sub "&File" { item OnFileOpen; separator; item OnExit; }
        }
        toolbar tool { item OnFileOpen; }
        statusbar status;
        splitframe right props : LineEdit { size 140; }
        popup context { item OnExit; }

        content splitter mainsplit horz {
            pos 2500;
            layout left : TreePaneLayout;
            tabs pages {
                tab "Log"   ctrl log : LineEdit;
                tab "Notes" ctrl notes : DocEdit;
            }
        }
    }

### Grammar

    file    := "forms" 1 ";" { "layouts" string ";" | form }
    form    := "form" name [ ":" type ] "{" { member } "}"
    member  := "title" string ";" | "size" int "," int ";"
             | "sizeable" ";" | "zoomable" ";"
             | "action" name "{" { aprop ";" } "}"
             | "menubar" name items | "toolbar" name items | "popup" name items
             | "statusbar" name ";"
             | ("frame" | "splitframe") side name ":" type "{" "size" int ";" "}"
             | "content" node
    aprop   := "text" string | "image" id | "key" id { "|" id } | "help" string
    items   := "{" { "item" name ";" | "separator" ";" | "sub" string items } "}"
    node    := "splitter" name ("horz" | "vert") "{" [ "pos" int { "," int } ";" ] { node } "}"
             | "tabs" name "{" { "tab" string node } "}"
             | ("layout" | "ctrl") name ":" type ";"
    side    := "left" | "top" | "right" | "bottom"

Order matters for bars and frames: the first one is outermost. Splitter
positions are in the 0 to 10000 range of `Splitter`. Sizes are in layout units
(`Zx`, `Zy`).

### Validation

Errors are reported as `file(line): message`.

- Names are unique within a form, across actions, bars, frames and content.
  Form names are unique within a file.
- C++ keywords cannot be names. Action names that would override a method of
  `Ctrl` or `TopWindow`, such as `Close`, `Layout` or `Paint`, are reserved.
- Every action has a text; every menu item refers to an existing action;
  toolbar items need an image.
- A splitter has at least two panes and, if positions are given, one less than
  the number of panes, increasing. Tabs have at least one page.
- Referenced `.lay` files and layouts must exist.
- `title`, `sizeable` and `zoomable` need base `TopWindow`.

## 5. Generated code

For `app.forms` the generator writes `app.forms.h` next to it. It starts with a
`// GENERATED` line and an include guard built from the file name and the form
names. `#pragma once` is not used, because TheIDE warns about it when it parses
the header on its own. The file is only written when its contents change.

Use it like a layout:

    #include <CtrlLib/CtrlLib.h>
    using namespace Upp;

    #define LAYOUTFILE <FormsDemo/app.lay>
    #include <CtrlCore/lay.h>

    #include "app.forms.h"

    struct MainWindow : WithMainForm<TopWindow> {
        void OnFileOpen() override { status = "Open"; }
        void OnExit() override     { Close(); }
    };

Layouts, and the headers of your own controls and `.iml` files, must be included
before the generated header.

### What is in the class

| From the form | Generated |
|---|---|
| Action `X` | `virtual void X() {}` and `void Add_X(Bar&)` |
| Menu bar, toolbar `m` | Member `MenuBar m` / `ToolBar m`, method `m_Bar(Bar&)` |
| Status bar `s` | Member `StatusBar s` |
| Popup `p` | `p_Bar(Bar&)` and `Show_p()` |
| Fixed frame `f` | Member such as `FrameRight<T> f` |
| Resizable frame `f` | Member `T f` and `SplitterFrame f_split` |
| Splitter, tabs | Member `Splitter` / `TabCtrl`, filled in the constructor |
| Layout `n : L` | Member `WithL<ParentCtrl> n`, initialised with `CtrlLayout(n)` |
| Control `n : T` | Member `T n` |

All elements are public members under their own names. To open a popup from a
control: `log.WhenBar = [this](Bar& bar) { context_Bar(bar); };`

The constructor calls `SetPos` twice when a splitter has more than one position:
on the first pass each position is limited by neighbours that still have their
default values.

## 6. Integration with TheIDE

### Registration

`RegisterFormsDesigner()` registers an `IdeModule`. It provides the file icon
(the one of layout files) and creates the designer for `*.forms`. The designer
is an `IdeDesigner`, so TheIDE treats it like the layout and image designers:
tabs, the Edit menu, saving, and "Edit as text".

### Events filled in by `ide/main.cpp`

| Event | Purpose |
|---|---|
| `FormsEditLayout(lay_file, layout)` | Open a layout in the layout designer |
| `FormsGotoHandler(forms_file, form, action)` | Open the handler, adding it if missing |
| `FormsCheckHandlers(forms_file, form, actions, exists)` | Which handlers are written |
| `FormsCustomCtrls(names)` | Control classes described by `.usc` files |

### New package file

"Forms file" is listed below "Layout file" and sets the extension `.forms`.

### When the header is regenerated

- By the designer, when it saves or is left, if the header is out of date.
- By `Ide::SaveFile0`, after a `.forms` file is edited as text. On an error the
  old header is kept and the message goes to the console.
- By `formsgen`, for use outside TheIDE.

### Handlers

The sources (`.cpp`, `.h`, `.cc`, `.cxx`, `.hpp`, not `*.forms.h`) in the folder
of the `.forms` file are searched for a class derived from `With<Form>`. This is
a textual search, not a C++ parser: comments and literals are blanked, then
identifiers and braces are matched. A handler counts as written if it is declared
in that class or defined as `Class::Handler(`. A missing one is inserted as
`void X() override {}` at the end of the class, in the editor, so it can be
undone. The class itself is not created; if there is none, the designer says so.

### Own controls

Classes declared with `ctrl` in the `.usc` files of the project's packages
(except `CtrlLib` and `CtrlCore`) appear in the toolbox and are drawn by their
`Paint` description. Other unknown classes are drawn as a labelled box.

## 7. Internal design

### Model

`FormFile` holds layout file names and an `Array<Form>`. A `Form` has actions,
an ordered array of `FormDecor` (bars, frames, popups) and one content tree of
`FormNode` (splitter, tabs, layout, control). The tree is owned through
`One<FormNode>` and `Array<FormNode>`.

### Editing and undo

Changes to a form go through `FormsDesigner::Apply`:

1. Write the model to text.
2. Run the change.
3. Write it again, then parse and validate the result.
4. If it is valid, keep it and push the old text on the undo stack. If not,
   restore the old text and show the error.

So undo is a stack of texts, and an edit that the parser would reject is never
kept. "New form" and "Remove form" use the same stack. The same writer gives one
canonical layout of the file.

### Structural rules

- A drop at an edge adds a pane to a splitter of the same direction, or wraps
  the target in a new splitter. A drop in the middle wraps it in tabs or adds a
  page.
- A splitter left with one pane, and tabs left with none, are removed.
- Adding or removing panes spreads them evenly. Moving a pane keeps its size.

### Drawing the form

`FormView` builds the form from real U++ widgets: bars, frames, splitters, tabs
and standard controls. Layout contents are painted by the code of the layout
designer (`LayoutItem::Paint`), including nested layouts. A transparent control
(`Glass`) lies on top and handles all mouse input, so the widgets below do not
react while designing. Preview uses the same `FormView` without that layer.

Menus in the designer return `false` from `HotKey`, so that an accelerator such
as `Ctrl+S` in the form does not take the key away from TheIDE.

## 8. New files

### `uppsrc/ide/FormDes` (model and generator)

| File | Contents |
|---|---|
| `FormDes.upp` | Package description |
| `FormDes.h` | `FormFile`, `Form`, `FormAction`, `FormDecor`, `FormNode`, `FormItem`, `HandlerTarget` and all functions of the package |
| `Model.cpp` | `ParseForms` (parser and validation), `CheckLayouts`, `Form::FindAction` |
| `Write.cpp` | `SaveForms`: the canonical text of a model |
| `Generate.cpp` | `GenerateFormsHeader`: the `With<Form>` templates |
| `Files.cpp` | `FormName` (name from file name), `UpdateFormsHeader` (write or check `.forms.h`) |
| `Edit.cpp` | `InsertNode`, `MoveNode`, `RemoveElement`, `Rename`, `UniqueName`, `CanMove`, `MoveDecor`, `MovePage`, `MovePane`, find functions |
| `Handlers.cpp` | `LocateHandler`: where a handler is, or where to insert it |
| `DESIGN.md` | This document |

### `uppsrc/ide/FormsDesigner` (designer)

| File | Contents |
|---|---|
| `FormsDesigner.upp` | Package description |
| `FormsDesigner.h` | `FormLayouts`, `FormView`, `PropertyPanel`, `HandlerPanel`, dialog functions, the four events and `RegisterFormsDesigner` |
| `Designer.cpp` | `FormsDesigner` (the `IdeDesigner`): toolbox, structure tree, canvas, mouse layer, drag and drop, commands, context menus, undo, load and save; `FormsDesignerModule` |
| `View.cpp` | `FormView` and `FormLayouts`: load layouts, build the form from widgets, action images and keys, `ShowFormPreview` |
| `Props.cpp` | `PropertyPanel` and `HandlerPanel`, both based on the layout designer's `PropertyPane` |
| `Dialogs.cpp` | Menu and toolbar item editor (`EditItems`), action editor (`EditActions`) |

### Command line tool

| File | Contents |
|---|---|
| `uppsrc/formsgen/formsgen.upp` | Package description |
| `uppsrc/formsgen/main.cpp` | `formsgen [--check] file.forms`. With `--check`, exit code 1 means the header is out of date |
| `uppsrc/formsgen/README.md` | Short user guide |

### Documentation

| File | Contents |
|---|---|
| `uppsrc/ide/app.tpp/FormsDesigner_en-us.tpp`, `.tppi` | Tutorial and reference, shown in the help of TheIDE as "Forms Designer" |

### Example and tests

| File | Contents |
|---|---|
| `examples/FormsDemo/FormsDemo.upp` | Package description |
| `examples/FormsDemo/app.lay` | Layouts used by the demo form |
| `examples/FormsDemo/app.forms`, `app.forms.h` | The demo form and its generated header |
| `examples/FormsDemo/main.cpp` | Application with the handlers |
| `autotest/FormDes/FormDes.upp`, `main.cpp` | Tests of the `FormDes` package |
| `autotest/FormDes/All/all.forms`, `all.forms.h`, `all.lay` | A form with every element, and its expected header |

## 9. Changes to existing TheIDE files

All changes to source files are additions.

| File | Change |
|---|---|
| `uppsrc/ide/ide.upp` | Adds `ide/FormsDesigner` to `uses` |
| `uppsrc/ide/ide.h` | Includes `<ide/FormsDesigner/FormsDesigner.h>` |
| `uppsrc/ide/main.cpp` | In `AppMain___`: calls `RegisterFormsDesigner()` and fills in the four events |
| `uppsrc/ide/idefile.cpp` | In `Ide::SaveFile0`: regenerates the header after saving a `.forms` file as text |
| `uppsrc/ide/NewPackageFile.cpp` | Adds the "Forms file" type |
| `uppsrc/ide/app.tpp/all.i` | Includes the help topic |
| `uppsrc/ide/app.tpp/index_en-us.tpp`, `.tppi` | Link to the help topic (the `.tppi` is regenerated) |

No file of `Core`, `CtrlCore`, `CtrlLib` or the layout designer is changed.

## 10. Building and testing

From the root of the repository, with `umk`:

    ./umk ./uppsrc ide CLANG -brs ./theide
    ./umk ./examples,./uppsrc FormsDemo CLANG -brs ./FormsDemo
    ./umk ./uppsrc formsgen CLANG -brs ./formsgen
    ./umk ./autotest,./uppsrc FormDes CLANG -bs +CONSOLE ./formtest && ./formtest

The test program covers parsing and writing round trips, the generated header
against the expected one, error messages, random editing operations with
validation after each, handler search and insertion, moving elements and form
names.

Platforms: used on Linux and macOS. Not yet tried on Windows. The GUI has no
automated tests.

## 11. Limitations and open points

- Comments and blank lines in a `.forms` file are lost when the designer saves
  it. It asks first if there are comments.
- Layouts are painted, not live. Standard controls outside the built-in list are
  shown as a box.
- Only `CtrlImg::` action images are drawn; images from your own `.iml` show a
  placeholder icon in the designer. The generated code uses them normally.
- Menu items do nothing in Preview.
- Handlers are searched only in the folder of the `.forms` file. The bold state
  is determined when the designer opens or the list of actions changes.
- The build does not run the generator. A `.forms` file changed outside TheIDE
  needs `formsgen` or a visit to the designer.
- The validator does not check element names against generated names such as
  `menu_Bar` or `Add_X`; the compiler reports such a clash.
- Form names must be unique across a program. The default names take care of
  this for files with different names.
- Possible next steps: a Windows test, and feedback from the community on the
  format and the generated code.
