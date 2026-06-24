[WorkbenchPluginAttribute(name: "Hermes Bridge - Dump Selection", category: "Hermes Bridge", shortcut: "Ctrl+Shift+H", wbModules: {"ResourceManager", "ScriptEditor"}, awesomeFontCode: 0xf0c5)]
class HermesBridgePlugin: ResourceManagerPlugin
{
	[Attribute("1", UIWidgets.CheckBox, "Dump full text content of selected resources (not just paths)")]
	bool m_DumpContent;

	[Attribute("1", UIWidgets.CheckBox, "Include Resource Browser selection")]
	bool m_DumpResourceBrowser;

	[Attribute("1", UIWidgets.CheckBox, "Include active Script Editor file/line")]
	bool m_DumpScriptEditor;

	[Attribute("C:/Program Files/Python311/python.exe", UIWidgets.EditBox, "Absolute path to the Python executable used to launch the sidecar notifier")]
	string m_PythonPath;

	[Attribute("1", UIWidgets.CheckBox, "Launch Hermes sidecar after dump (requires sidecar installed)")]
	bool m_LaunchSidecar;

	[Attribute("http://localhost:8765", UIWidgets.EditBox, "Sidecar base URL")]
	string m_SidecarUrl;

	override void Run()
	{
		HermesContext context = new HermesContext();
		context.timestamp = GetCurrentTimestamp();
		context.project = Workbench.GetCurrentGameProjectFile();

		if (m_DumpResourceBrowser)
			DumpResourceBrowser(context);

		if (m_DumpScriptEditor)
			DumpScriptEditor(context);

		string json = context.ToJson();
		string outPath = "$profile:HermesBridge/context.json";
		WriteTextFile(outPath, json);

		Print("HermesBridge context written to " + outPath);

		System.ExportToClipboard(context.resources.Get(0).path);

		if (m_LaunchSidecar)
			NotifySidecar(context);
	}

	void DumpResourceBrowser(HermesContext context)
	{
		ResourceManager resourceManager = Workbench.GetModule(ResourceManager);
		if (!resourceManager) return;

		array<ResourceName> selection = {};
		resourceManager.GetResourceBrowserSelection(selection.Insert, true);

		foreach (ResourceName resName : selection)
		{
			HermesResourceEntry entry = new HermesResourceEntry();
			entry.path = resName.GetPath();
			entry.name = resName;
			entry.source = "ResourceBrowser";

			if (m_DumpContent)
				entry.content = ReadResourceText(entry.path);

			context.resources.Insert(entry);
		}
	}

	void DumpScriptEditor(HermesContext context)
	{
		ScriptEditor scriptEditor = Workbench.GetModule(ScriptEditor);
		if (!scriptEditor) return;

		string file;
		if (!scriptEditor.GetCurrentFile(file)) return;

		HermesResourceEntry entry = new HermesResourceEntry();
		entry.path = file;
		entry.name = file;
		entry.source = "ScriptEditor";

		string absPath;
		if (Workbench.GetAbsolutePath(file, absPath))
			entry.absolutePath = absPath;

		scriptEditor.GetLineText(entry.currentLine, -1);

		if (m_DumpContent)
			entry.content = ReadResourceText(file);

		context.resources.Insert(entry);
	}

	string ReadResourceText(string path)
	{
		FileHandle file = FileIO.OpenFile(path, FileMode.READ);
		if (file == 0)
			return "";

		string content;
		string line;
		while (file.FGets(line) >= 0)
		{
			content += line;
			content += "\n";
		}
		file.CloseFile();
		return content;
	}

	void WriteTextFile(string path, string text)
	{
		FileHandle file = FileIO.OpenFile(path, FileMode.WRITE);
		if (file == 0)
		{
			Print("HermesBridge failed to write " + path, LogLevel.ERROR);
			return;
		}
		file.FPrint(text);
		file.CloseFile();
	}

	void NotifySidecar(HermesContext context)
	{
		string url = m_SidecarUrl + "/notify";
		string payload = "{\"project\":\"" + context.project + "\",\"timestamp\":\"" + context.timestamp + "\"}";

		ProcessHandle handle = Workbench.RunProcess(m_PythonPath, {"-m", "reforger_workbench_mcp.client", url, payload});
		if (!handle)
			Print("HermesBridge: could not launch sidecar notifier", LogLevel.WARNING);
	}

	string GetCurrentTimestamp()
	{
		int y, m, d, h, min, s;
		System.GetYearMonthDayUTC(y, m, d);
		System.GetHourMinuteSecondUTC(h, min, s);
		return string.Format("%1-%2-%3T%4-%5-%6", y.ToString(), PadTwo(m), PadTwo(d), PadTwo(h), PadTwo(min), PadTwo(s));
	}

	string PadTwo(int value)
	{
		string s = value.ToString();
		if (s.Length() == 1)
			return "0" + s;
		return s;
	}
}

class HermesResourceEntry
{
	string path;
	string name;
	string source;
	string absolutePath;
	string currentLine;
	string content;

	string ToJson()
	{
		return string.Format(
			"{\"path\":\"%1\",\"name\":\"%2\",\"source\":\"%3\",\"absolutePath\":\"%4\",\"currentLine\":\"%5\",\"content\":\"%6\"}",
			JsonEscape(path), JsonEscape(name), JsonEscape(source), JsonEscape(absolutePath), JsonEscape(currentLine), JsonEscape(content)
		);
	}

	static string JsonEscape(string input)
	{
		string output;
		for (int i = 0; i < input.Length(); i++)
		{
			string c = input.Substring(i, 1);
			int code = input.ToUnicode(i);
			if (c == "\\")
				output += "\\\\";
			else if (c == "\"")
				output += "\\\"";
			else if (c == "\b")
				output += "\\b";
			else if (c == "\f")
				output += "\\f";
			else if (c == "\n")
				output += "\\n";
			else if (c == "\r")
				output += "\\r";
			else if (c == "	")
				output += "\	";
			else if (code < 0x20)
				output += string.Format("\\u%1", code.ToString(4));
			else
				output += c;
		}
		return output;
	}
}

class HermesContext
{
	string timestamp;
	string project;
	ref array<ref HermesResourceEntry> resources = new array<ref HermesResourceEntry>();

	string ToJson()
	{
		string entriesJson;
		for (int i = 0; i < resources.Count(); i++)
		{
			if (i > 0)
				entriesJson += ",";
			entriesJson += resources.Get(i).ToJson();
		}
		return string.Format("{\"timestamp\":\"%1\",\"project\":\"%2\",\"resources\":[%3]}", HermesResourceEntry.JsonEscape(timestamp), HermesResourceEntry.JsonEscape(project), entriesJson);
	}
}
