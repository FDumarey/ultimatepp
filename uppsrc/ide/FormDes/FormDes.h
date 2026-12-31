#ifndef _ide_FormDes_FormDes_h_
#define _ide_FormDes_FormDes_h_

#include <Core/Core.h>

namespace Upp {

// Model of a .forms file. Depends on Core only, so it can be tested
// without a GUI and used from a command line tool.

struct FormAction {
	String name, text, image, key, help;
	int    line = 0;
};

struct FormItem {
	enum { ITEM, SEPARATOR, SUB };

	int             kind = ITEM;
	String          action;     // ITEM
	String          text;       // SUB
	Array<FormItem> sub;        // SUB
	int             line = 0;
};

struct FormNode {
	enum { SPLITTER, TABS, LAYOUT, CTRL };

	int             kind = CTRL;
	String          name;
	String          type;       // control class or layout name
	bool            vert = false;
	Vector<int>     pos;        // splitter positions, 0..10000
	String          tab;        // tab title, if the parent is TABS
	Array<FormNode> child;
	int             line = 0;
};

struct FormDecor {
	enum { MENUBAR, TOOLBAR, STATUSBAR, FRAME, SPLITFRAME, POPUP };

	int             kind = MENUBAR;
	String          name;
	String          side;       // left, top, right, bottom
	String          type;       // control class of FRAME and SPLITFRAME
	int             size = 0;
	Array<FormItem> item;
	int             line = 0;
};

struct Form {
	String            name;
	String            base = "TopWindow";
	String            title;
	Size              size = Size(0, 0);
	bool              sizeable = false;
	bool              zoomable = false;
	Array<FormAction> action;
	Array<FormDecor>  decor;    // order is significant: first is outermost
	One<FormNode>     content;
	int               line = 0;

	const FormAction *FindAction(const String& name) const;
};

struct FormFile {
	Vector<String> layouts;     // .lay files, relative to the .forms file
	Array<Form>    form;
};

// All functions that can fail throw CParser::Error with "file(line): message"
void   ParseForms(FormFile& f, const String& text, const String& filename);
String SaveForms(const FormFile& f);
void   CheckLayouts(const FormFile& f, const String& filename);
String GenerateFormsHeader(const FormFile& f, const String& source_name);

// Rewrites "path".h if it differs from what the .forms file describes.
// Returns true if it differed. With check_only nothing is written.
// Name for a window of a .forms file, so that each file has its own classes
String FormName(const String& path);
bool   UpdateFormsHeader(const String& path, bool check_only = false);

// Editing, used by the designer
enum { AT_CENTER, AT_LEFT, AT_RIGHT, AT_TOP, AT_BOTTOM };

FormNode  *FindNode(Form& f, const String& name);
FormNode  *FindParent(Form& f, const String& name);
FormDecor *FindDecor(Form& f, const String& name);
String     UniqueName(const Form& f, const String& prefix, const FormNode *also = NULL);
void       InsertNode(Form& f, const String& target, int where, One<FormNode>&& node);
bool       MoveNode(Form& f, const String& name, const String& target, int where);
// Move a bar or frame, a tab page or a splitter pane among its neighbours
bool       CanMove(Form& f, const String& name, int delta);
bool       MovePage(Form& f, const String& name, int delta);
bool       MovePane(Form& f, const String& name, int delta);
bool       MoveDecor(Form& f, const String& name, int delta);

// Where the handler of an action is, or has to be added, in the C++ sources
struct HandlerTarget : Moveable<HandlerTarget> {
	String path;
	String classname;
	int    line = 0;   // from 0
	int    column = 0; // in characters
	String insert;     // text to insert there; empty if the handler exists
};

// "source" maps file paths to their text; false if no class derives from With<form>
bool       LocateHandler(const VectorMap<String, String>& source, const String& form,
                         const String& action, HandlerTarget& target);

bool       RemoveElement(Form& f, const String& name);
void       Rename(Form& f, const String& from, const String& to);

}

#endif
