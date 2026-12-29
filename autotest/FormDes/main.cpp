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

	LOG("============ OK");
}
