#ifndef CSV_EXPORTER_H
#define CSV_EXPORTER_H

#include <SupportDefs.h>

class SizeNode;

// Writes a folder and everything in it to a CSV file, with one line per file or
// folder.
status_t WriteCsv(const SizeNode& root, const char* filePath);

#endif	// CSV_EXPORTER_H
