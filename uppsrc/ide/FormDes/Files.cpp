#include "FormDes.h"

namespace Upp {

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
