#include <ide/FormDes/FormDes.h>

using namespace Upp;

static String Error(const String& body)
{
	try {
		FormFile f;
		ParseForms(f, "forms 1;\n" + body, "t.forms");
		CheckLayouts(f, "t.forms");
	}
	catch(CParser::Error& e) {
		return e;
	}
	return String();
}

static void Expect(const String& body, const char *part)
{
	String e = Error(body);
	ASSERT(e.Find(part) >= 0);
}

// every edit must leave a form that can be written and read back
static void Valid(FormFile& f)
{
	FormFile g;
	try {
		ParseForms(g, SaveForms(f), "edit.forms");
	}
	catch(CParser::Error& e) {
		Cout() << e << '\n' << SaveForms(f);
		Cout().Flush();
		NEVER();
	}
}

static One<FormNode> Ctl(const String& name)
{
	One<FormNode> n;
	n.Create();
	n->name = name;
	n->type = "LineEdit";
	return n;
}

static void TestEdit()
{
	FormFile f;
	ParseForms(f, "forms 1; form F {}", "e.forms");
	Form& q = f.form[0];
	InsertNode(q, "", AT_CENTER, Ctl("a"));
	InsertNode(q, "a", AT_RIGHT, Ctl("b"));
	ASSERT(q.content->kind == FormNode::SPLITTER && !q.content->vert);
	InsertNode(q, "a", AT_LEFT, Ctl("c"));
	ASSERT(q.content->child.GetCount() == 3 && q.content->pos.GetCount() == 2);
	ASSERT(q.content->child[0].name == "c");
	InsertNode(q, "b", AT_BOTTOM, Ctl("d"));
	InsertNode(q, "d", AT_CENTER, Ctl("e"));
	ASSERT(FindParent(q, "e")->kind == FormNode::TABS);
	Valid(f);
	ASSERT(!MoveNode(q, q.content->name, "a", AT_LEFT));
	ASSERT(!MoveNode(q, FindParent(q, "e")->name, "e", AT_LEFT));
	ASSERT(MoveNode(q, "a", "e", AT_TOP));
	Valid(f);
	ASSERT(MoveNode(q, "c", q.content->name, AT_BOTTOM));
	Valid(f);
	// moving next to the container that disappears by the move
	ParseForms(f, "forms 1; form F { content splitter s horz { ctrl a : LineEdit; ctrl b : LineEdit; } }", "e.forms");
	ASSERT(MoveNode(f.form[0], "a", "s", AT_TOP));
	Valid(f);
	ASSERT(f.form[0].content->vert && f.form[0].content->child[0].name == "a");
	Rename(f.form[0], "a", "z");
	ASSERT(FindNode(f.form[0], "z"));

	// random operations never leave the form invalid
	SeedRandom(1);
	ParseForms(f, "forms 1; form F {}", "e.forms");
	Form& r = f.form[0];
	Vector<String> names;
	for(int i = 0; i < 3000; i++) {
		int op = Random(10);
		String x = names.GetCount() ? names[Random(names.GetCount())] : String();
		String y = names.GetCount() ? names[Random(names.GetCount())] : String();
		if(op < 4) {
			String id = "n" + AsString(i);
			InsertNode(r, x, Random(5), Ctl(id));
			names.Add(id);
		}
		else
		if(op < 7)
			MoveNode(r, x, y, Random(5));
		else
			RemoveElement(r, x);
		names.Clear();
		Vector<const FormNode *> todo;
		if(r.content)
			todo.Add(~r.content);
		while(todo.GetCount()) {
			const FormNode *n = todo.Pop();
			names.Add(n->name);
			for(const FormNode& c : n->child)
				todo.Add(&c);
		}
		Valid(f);
	}
}

// applies the insertion of a target to the source
String Inserted(const String& src, const HandlerTarget& t)
{
	Vector<String> line = Split(src, '\n', false);
	String s = line[t.line];
	line[t.line] = s.Left(t.column) + t.insert + s.Mid(t.column);
	return Join(line, "\n");
}

HandlerTarget Locate(const String& src)
{
	VectorMap<String, String> source;
	source.Add("main.cpp", src);
	HandlerTarget t;
	ASSERT(LocateHandler(source, "Main", "OnOpen", t));
	return t;
}

void TestMove()
{
	FormFile f;
	ParseForms(f, "forms 1; form F { menubar a {} statusbar b; content splitter s horz { pos 2000, 7000; "
	              "ctrl x : LineEdit; ctrl y : LineEdit; ctrl z : LineEdit; } }", "m.forms");
	Form& m = f.form[0];
	ASSERT(!CanMove(m, "a", -1) && CanMove(m, "a", 1) && !CanMove(m, "b", 1));
	ASSERT(!CanMove(m, "s", -1) && !CanMove(m, "s", 1) && !CanMove(m, String(), 1));
	ASSERT(!CanMove(m, "x", -1) && CanMove(m, "y", -1) && CanMove(m, "y", 1) && !CanMove(m, "z", 1));
	ASSERT(MovePane(m, "x", 1)); // widths 2000, 5000, 3000 travel with their panes
	FormNode& s = *FindNode(m, "s");
	ASSERT(s.child[0].name == "y" && s.child[1].name == "x");
	ASSERT(s.pos[0] == 5000 && s.pos[1] == 7000);
	ASSERT(!MovePane(m, "y", -1) && !MovePane(m, "a", 1));
}

void TestHandlers()
{
	String head = "#include \"a.forms.h\"\nWithMain<TopWindow> *global;\n// struct X : WithMain<TopWindow> {\n";
	String src = head + "struct App : WithMain<TopWindow> {\n\tvoid Other() { OnOpen(); \"}\"; }\n};\n";
	HandlerTarget t = Locate(src);
	ASSERT(t.classname == "App" && t.insert == "\tvoid OnOpen() override {}\n" && t.line == 5 && t.column == 0);
	HandlerTarget u = Locate(Inserted(src, t));
	ASSERT(u.insert.IsEmpty() && u.line == 5 && u.column == 6);

	String one = "class App : public WithMain<TopWindow> {};\n";
	t = Locate(one);
	ASSERT(t.line == 0 && Locate(Inserted(one, t)).insert.IsEmpty());

	t = Locate("struct App : WithMain<TopWindow> {\n\tvoid OnOpen() override;\n};\nvoid App::OnOpen()\n{\n}\n");
	ASSERT(t.insert.IsEmpty() && t.line == 3);

	VectorMap<String, String> source;
	source.Add("x.cpp", "WithMain<TopWindow> w;\n");
	HandlerTarget n;
	ASSERT(!LocateHandler(source, "Main", "OnOpen", n));
}

CONSOLE_APP_MAIN
{
	StdLogSetup(LOG_COUT | LOG_FILE);

	String path = AppendFileName(GetFileFolder(__FILE__), "All/all.forms");
	FormFile a, b;
	ParseForms(a, LoadFile(path), path);
	CheckLayouts(a, path);
	String saved = SaveForms(a);
	ParseForms(b, saved, path);
	ASSERT(SaveForms(b) == saved);
	ASSERT(GenerateFormsHeader(a, "all.forms") == GenerateFormsHeader(b, "all.forms"));
	ASSERT(GenerateFormsHeader(a, "all.forms") == LoadFile(path + ".h"));
	ParseForms(b, "\xef\xbb\xbf" + saved, path); // byte order mark

	Expect("form F { toolbar t { item X; } }", "unknown action 'X'");
	Expect("form F { action X { text \"x\"; } toolbar t { item X; } }", "with an image");
	Expect("form F { action Close { text \"x\"; } }", "reserved");
	Expect("form F { action X { } }", "has no text");
	Expect("form F { statusbar s; statusbar s; }", "used twice");
	Expect("form F { menubar a {} menubar b {} }", "one menubar");
	Expect("form F { content splitter s horz { ctrl a : LineEdit; } }", "at least two");
	Expect("form F { content splitter s horz { pos 1, 2; ctrl a : LineEdit; ctrl b : LineEdit; } }", "needs 1 positions");
	Expect("form F { content layout a : Nothing; }", "unknown layout");
	Expect("form F { content ctrl class : LineEdit; }", "cannot be used");
	Expect("form F : ParentCtrl { title \"x\"; }", "need base TopWindow");
	Expect("form F {} form F {}", "used twice");
	Expect("form F { title \"x\" }", "t.forms(2,");
	Expect("form F { bogus; }", "unknown keyword");

	TestEdit();
	TestHandlers();
	TestMove();
	ASSERT(FormName("/a/test.forms") == "TestForm" && FormName("main_window.forms") == "MainWindowForm");
	ASSERT(FormName("LoginForm.forms") == "LoginForm" && FormName("2nd.forms") == "Form2ndForm");
	ASSERT(FormName("_.forms") == "MainForm");

	LOG("============ OK");
}
