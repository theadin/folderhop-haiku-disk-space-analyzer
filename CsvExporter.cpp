#include "CsvExporter.h"

#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <time.h>

#include <string>

#include "SizeNode.h"


// Puts text in quotes, so that commas and line breaks in file names do not
// break the table. Quotes inside the text are doubled.
static std::string
QuoteForCsv(const std::string& text)
{
	std::string quoted = "\"";
	for (size_t i = 0; i < text.size(); i++) {
		if (text[i] == '"')
			quoted += '"';
		quoted += text[i];
	}
	quoted += '"';
	return quoted;
}


// Formats a date so that spreadsheets recognise it and it sorts correctly.
static std::string
FormatDate(time_t date)
{
	struct tm parts;
	char text[32];
	if (localtime_r(&date, &parts) == NULL
		|| strftime(text, sizeof(text), "%Y-%m-%d %H:%M:%S", &parts) == 0) {
		return "";
	}

	return text;
}


// Writes one item, followed by everything inside it.
static void
WriteNode(FILE* file, const SizeNode& node, const std::string& path)
{
	fprintf(file,
		"%s,%s,%" PRId64 ",%" PRId64 ",%" PRId64 ",%" PRId64 ",%s\r\n",
		QuoteForCsv(path).c_str(), node.isFolder ? "Folder" : "File",
		(int64_t)node.size, (int64_t)node.allocated,
		(int64_t)node.fileCount, (int64_t)node.folderCount,
		FormatDate(node.modified).c_str());

	for (size_t i = 0; i < node.children.size(); i++) {
		const SizeNode& child = *node.children[i];
		WriteNode(file, child, JoinPath(path, child.name));
	}
}


status_t
WriteCsv(const SizeNode& root, const char* filePath)
{
	FILE* file = fopen(filePath, "wb");
	if (file == NULL)
		return errno;

	// The first three bytes mark the file as UTF-8, which Excel needs to show
	// accented characters correctly.
	fputs("\xEF\xBB\xBF", file);
	fputs("Path,Type,Size (bytes),Allocated (bytes),Files,Folders,Modified\r\n",
		file);
	WriteNode(file, root, root.FullPath());

	// A full disk may only be noticed when the file is closed.
	const bool writeFailed = ferror(file) != 0;
	const bool closeFailed = fclose(file) != 0;
	if (writeFailed)
		return B_IO_ERROR;
	if (closeFailed)
		return errno;

	return B_OK;
}
