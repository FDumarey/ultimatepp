#include <ide/FormDes/FormDes.h>

using namespace Upp;

CONSOLE_APP_MAIN
{
	Vector<String> arg = clone(CommandLine());
	bool check = arg.GetCount() && arg[0] == "--check";
	if(check)
		arg.Remove(0);
	if(arg.GetCount() != 1) {
		Cerr() << "Usage: formsgen [--check] file.forms\n"
		          "Writes file.forms.h next to the source.\n"
		          "--check only reports whether that header is up to date.\n";
		SetExitCode(2);
		return;
	}
	String path = NormalizePath(arg[0]);
	String target = path + ".h";
	try {
		if(!FileExists(path))
			throw CParser::Error(path + ": file not found");
		FormFile f;
		ParseForms(f, LoadFile(path), path);
		CheckLayouts(f, path);
		String h = GenerateFormsHeader(f, GetFileName(path));
		String old = LoadFile(target);
		old.Replace("\r\n", "\n");
		if(old == h)
			return;
		if(check) {
			Cerr() << target << " is out of date\n";
			SetExitCode(1);
		}
		else
		if(!SaveFile(target, h)) {
			Cerr() << "cannot write " << target << '\n';
			SetExitCode(1);
		}
	}
	catch(CParser::Error& e) {
		Cerr() << e << '\n';
		SetExitCode(1);
	}
}
