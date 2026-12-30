#include "FormDes.h"

namespace Upp {

// Finding the override of an action handler in the user's C++ sources. This is
// not a C++ parser: comments and literals are blanked, then identifiers and
// braces are matched.

namespace {

String Blank(const String& src)
{
	StringBuffer r;
	r.Cat(~src, src.GetCount());
	int n = src.GetCount();
	auto Erase = [&](int i) { if(r[i] != '\n') r[i] = ' '; };
	for(int i = 0; i < n; i++) {
		if(src[i] == '/' && i + 1 < n && src[i + 1] == '/')
			while(i < n && src[i] != '\n')
				Erase(i++);
		else
		if(src[i] == '/' && i + 1 < n && src[i + 1] == '*') {
			Erase(i++);
			Erase(i++);
			while(i < n && !(src[i] == '*' && i + 1 < n && src[i + 1] == '/'))
				Erase(i++);
			if(i + 1 < n) {
				Erase(i++);
				Erase(i);
			}
		}
		else
		if(src[i] == '\"' || src[i] == '\'' && (i == 0 || !IsAlNum(src[i - 1]))) {
			int quote = src[i];
			for(i++; i < n && src[i] != quote && src[i] != '\n'; i++) {
				if(src[i] == '\\' && i + 1 < n)
					Erase(i++);
				Erase(i);
			}
		}
	}
	return String(r);
}

bool IsIdChar(int c)      { return IsAlNum(c) || c == '_'; }

// next whole identifier "id" at or after "from", -1 if there is none
int FindId(const String& code, const String& id, int from)
{
	for(int q = code.Find(id, from); q >= 0; q = code.Find(id, q + 1))
		if((q == 0 || !IsIdChar(code[q - 1])) &&
		   (q + id.GetCount() >= code.GetCount() || !IsIdChar(code[q + id.GetCount()])))
			return q;
	return -1;
}

int SkipSpaces(const String& code, int i)
{
	while(i < code.GetCount() && IsSpace(code[i]))
		i++;
	return i;
}

String IdAt(const String& code, int i)
{
	int b = i;
	while(i < code.GetCount() && IsIdChar(code[i]))
		i++;
	return code.Mid(b, i - b);
}

String IdBefore(const String& code, int i)
{
	while(i > 0 && IsSpace(code[i - 1]))
		i--;
	int e = i;
	while(i > 0 && IsIdChar(code[i - 1]))
		i--;
	return code.Mid(i, e - i);
}

// Class deriving from With<form>: its name and the position of its '{'
bool FindClass(const String& code, const String& form, String& name, int& brace)
{
	String base = "With" + form;
	for(int q = FindId(code, base, 0); q >= 0; q = FindId(code, base, q + 1)) {
		int b = q; // start of the declaration
		while(b > 0 && findarg(code[b - 1], ';', '{', '}') < 0)
			b--;
		String head = code.Mid(b, q - b);
		int k = FindId(head, "struct", 0);
		if(k >= 0)
			k += 6;
		else {
			k = FindId(head, "class", 0);
			if(k >= 0)
				k += 5;
		}
		if(k < 0)
			continue;
		k = SkipSpaces(head, k);
		String id = IdAt(head, k);
		int colon = head.Find(':', k + id.GetCount());
		int open = code.Find('{', q);
		if(IsNull(id) || colon < 0 || open < 0)
			continue;
		name = id;
		brace = open;
		return true;
	}
	return false;
}

void SetPlace(HandlerTarget& t, const String& src, int pos)
{
	int line = 0, start = 0;
	for(int i = 0; i < pos; i++)
		if(src[i] == '\n') {
			line++;
			start = i + 1;
		}
	t.line = line;
	t.column = ToUtf32(src.Mid(start, pos - start)).GetCount();
}

}

bool LocateHandler(const VectorMap<String, String>& source, const String& form,
                   const String& action, HandlerTarget& t)
{
	Vector<String> code;
	for(const String& s : source.GetValues())
		code.Add(Blank(s));

	int file = -1, brace = 0;
	for(int i = 0; i < code.GetCount() && file < 0; i++)
		if(FindClass(code[i], form, t.classname, brace))
			file = i;
	if(file < 0)
		return false;

	t.insert.Clear();

	for(int i = 0; i < code.GetCount(); i++) { // void Class::OnX() {
		const String& c = code[i];
		for(int q = FindId(c, t.classname, 0); q >= 0; q = FindId(c, t.classname, q + 1)) {
			int k = SkipSpaces(c, q + t.classname.GetCount());
			if(c.Mid(k, 2) != "::")
				continue;
			k = SkipSpaces(c, k + 2);
			if(IdAt(c, k) == action && c[SkipSpaces(c, k + action.GetCount())] == '(') {
				t.path = source.GetKey(i);
				SetPlace(t, source[i], k);
				return true;
			}
		}
	}

	t.path = source.GetKey(file);
	const String& c = code[file];
	int level = 0;
	int close = -1;
	for(int i = brace; i < c.GetCount(); i++) {
		if(c[i] == '{')
			level++;
		else
		if(c[i] == '}') {
			if(--level == 0) {
				close = i;
				break;
			}
		}
		else
		if(level == 1 && IsIdChar(c[i]) && !IsIdChar(c[i - 1]) && IdAt(c, i) == action
		   && IdBefore(c, i) == "void" && c[SkipSpaces(c, i + action.GetCount())] == '(') {
			SetPlace(t, source[file], i);
			return true;
		}
	}
	if(close < 0)
		return false;

	int start = close;
	while(start > 0 && (c[start - 1] == ' ' || c[start - 1] == '\t'))
		start--;
	bool own_line = start == 0 || c[start - 1] == '\n';
	String indent = own_line ? source[file].Mid(start, close - start) : String();
	String handler = indent + "\tvoid " + action + "() override {}\n";
	SetPlace(t, source[file], own_line ? start : close);
	t.insert = own_line ? handler : "\n" + handler;
	return true;
}

}
