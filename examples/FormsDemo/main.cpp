#include <CtrlLib/CtrlLib.h>

using namespace Upp;

#define LAYOUTFILE <FormsDemo/app.lay>
#include <CtrlCore/lay.h>

#include "app.forms.h"

struct MainWindow : WithMainForm<TopWindow> {

	void OnFileOpen() override  { status = "Open"; log.Insert(0, "Open\n"); }
	void OnFileSave() override  { status = "Save"; }
	void OnExit() override      { Close(); }
	void OnClearLog() override  { log.Clear(); }

	MainWindow()
	{
		int root = 0;
		left.tree.SetRoot(CtrlImg::Dir(), "Project");
		left.tree.Add(root, CtrlImg::File(), "app.forms");
		left.tree.Add(root, CtrlImg::File(), "app.lay");
		left.tree.Open(root);
		log.WhenBar = [this](Bar& bar) { logpopup_Bar(bar); };
		status = "Ready";
	}
};

GUI_APP_MAIN
{
	MainWindow().Run();
}
