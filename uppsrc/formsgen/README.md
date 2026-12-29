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

## In TheIDE (phase 2)

Opening a `.forms` file shows the structure tree and the window, with
"Preview form" to try it as a real window. Changes are made as text ("Edit as
text"); saving rewrites the `.forms.h`. Layout contents are drawn as in the
layout designer, they are not live widgets.
