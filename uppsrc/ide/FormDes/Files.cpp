#include "FormDes.h"

namespace Upp {

String FormName(const String& path)
{
	String r;
	bool start = true;
	for(byte c : GetFileTitle(path))
		if(c < 128 && IsAlNum(c)) {
			r.Cat(start ? ToUpper(c) : c);
			start = false;
		}
		else
			start = true; // "main_window" is MainWindow
	if(r.IsEmpty())
		r = "Main";
	if(IsDigit(r[0]))
		r = "Form" + r;
	if(!ToLower(r).EndsWith("form"))
		r << "Form";
	return r;
}

bool UpdateFormsHeader(const String& path, bool check_only)
{
	FormFile f;
	ParseForms(f, LoadFile(path), path);
	CheckLayouts(f, path);
	String h = GenerateFormsHeader(f, GetFileName(path));
	String target = path + ".h";
	String old = LoadFile(target);
	old.Replace("\r\n", "\n");
	if(old == h)
		return false;
	if(!check_only && !SaveFile(target, h))
		throw CParser::Error("cannot write " + target);
	return true;
}

}
