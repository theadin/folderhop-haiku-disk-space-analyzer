#include "SizeListViews.h"

#include <Bitmap.h>
#include <InterfaceDefs.h>
#include <ListView.h>
#include <Message.h>
#include <Messenger.h>
#include <Mime.h>
#include <Window.h>

#include <math.h>
#include <stdio.h>

#include <algorithm>
#include <queue>
#include <string>

#include "Messages.h"
#include "PercentBar.h"
#include "SizeNode.h"


// How many files the list of largest files shows.
static const size_t kMaxLargestFiles = 1000;

// Icon size and the space around it, in pixels.
static const float kIconSize = 16.0f;
static const float kIconMargin = 4.0f;

// The columns of the folder tree.
enum {
	kTreeName = 0,
	kTreePercent,
	kTreeSize,
	kTreeAllocated,
	kTreeItems,
	kTreeFiles,
	kTreeFolders,
	kTreeModified
};

// The columns of the list of largest files.
enum {
	kFileName = 0,
	kFileSize,
	kFileAllocated,
	kFileModified,
	kFileFolder
};


// #pragma mark - Columns and fields


// Adds right-click support to any column type. BColumnListView hands mouse
// clicks on rows to the column, not to the list itself.
template<class BaseColumn>
class ClickableColumn : public BaseColumn {
public:
	using BaseColumn::BaseColumn;

	virtual void MouseDown(BColumnListView* parent, BRow* row, BField* field,
		BRect fieldRect, BPoint point, uint32 buttons)
	{
		if ((buttons & B_SECONDARY_MOUSE_BUTTON) != 0) {
			SizeListView* list = dynamic_cast<SizeListView*>(parent);
			if (list != NULL)
				list->RequestContextMenu();
		}
	}
};


// An item's name together with its icon. The icon belongs to the list.
class NameField : public BStringField {
public:
	NameField(const char* name, const BBitmap* icon)
		:
		BStringField(name),
		fIcon(icon)
	{
	}

	const BBitmap* Icon() const { return fIcon; }

private:
	const BBitmap*	fIcon;
};


// Draws an icon followed by the name.
class NameColumn : public BStringColumn {
public:
	using BStringColumn::BStringColumn;

	virtual void DrawField(BField* field, BRect rect, BView* parent)
	{
		// Draw the icon, vertically centred, with its transparency.
		NameField* nameField = dynamic_cast<NameField*>(field);
		if (nameField != NULL && nameField->Icon() != NULL) {
			const float top
				= floorf(rect.top + (rect.Height() + 1 - kIconSize) / 2);
			parent->PushState();
			parent->SetDrawingMode(B_OP_ALPHA);
			parent->SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_OVERLAY);
			parent->DrawBitmap(nameField->Icon(),
				BPoint(rect.left + kIconMargin, top));
			parent->PopState();
		}

		// Draw the name in the remaining space.
		rect.left += kIconSize + kIconMargin;
		BStringColumn::DrawField(field, rect, parent);
	}

	virtual float GetPreferredWidth(BField* field, BView* parent) const
	{
		return BStringColumn::GetPreferredWidth(field, parent)
			+ kIconSize + kIconMargin;
	}
};


// A percentage from 0 to 100.
class PercentField : public BField {
public:
	PercentField(float percent)
		:
		fPercent(percent)
	{
	}

	float Percent() const { return fPercent; }

private:
	float			fPercent;
};


// Draws a percentage as a bar with the number on top.
class PercentColumn : public BTitledColumn {
public:
	using BTitledColumn::BTitledColumn;

	virtual void DrawField(BField* field, BRect rect, BView* parent)
	{
		PercentField* percentField = dynamic_cast<PercentField*>(field);
		if (percentField == NULL)
			return;

		const float percent = percentField->Percent();
		DrawPercentBar(parent, rect.InsetByCopy(3.0f, 2.0f), percent);

		// Draw the number in the row's normal text colour.
		char text[32];
		snprintf(text, sizeof(text), "%.1f %%", percent);
		DrawString(text, parent, rect);
	}

	virtual int CompareFields(BField* field1, BField* field2)
	{
		const float first = static_cast<PercentField*>(field1)->Percent();
		const float second = static_cast<PercentField*>(field2)->Percent();
		if (first < second)
			return -1;
		return first > second ? 1 : 0;
	}

	virtual bool AcceptsField(const BField* field) const
	{
		return dynamic_cast<const PercentField*>(field) != NULL;
	}
};


// #pragma mark - Helpers


// Loads the small system icon for a file type. Returns NULL if there is none.
static BBitmap*
LoadTypeIcon(const char* fileType)
{
	BBitmap* icon = new BBitmap(
		BRect(0, 0, kIconSize - 1, kIconSize - 1), B_RGBA32);
	BMimeType type(fileType);
	if (icon->InitCheck() != B_OK || type.GetIcon(icon, B_MINI_ICON) != B_OK) {
		delete icon;
		return NULL;
	}

	return icon;
}


// The name to show for an item.
static std::string
DisplayName(const SizeNode* node)
{
	if (node->isRepeatedHardLink)
		return node->name + " (hard link, already counted)";

	return node->name;
}


// Integer columns hold 32 bit numbers, so limit very large counts.
static int32
ToInt32(int64 number)
{
	return (int32)std::min(number, (int64)INT32_MAX);
}


// Sorts files so that the smallest is on top of the priority queue.
struct IsLargerFile {
	bool operator()(const SizeNode* first, const SizeNode* second) const
	{
		return first->size > second->size;
	}
};

typedef std::priority_queue<SizeNode*, std::vector<SizeNode*>, IsLargerFile>
	LargestFilesQueue;


// Goes through a folder and keeps only the largest files in the queue.
static void
CollectLargestFiles(const SizeNode* folder, LargestFilesQueue& largest)
{
	for (size_t i = 0; i < folder->children.size(); i++) {
		SizeNode* child = folder->children[i].get();
		if (child->isFolder) {
			CollectLargestFiles(child, largest);
			continue;
		}

		// Once the queue is full, drop the smallest file each time.
		largest.push(child);
		if (largest.size() > kMaxLargestFiles)
			largest.pop();
	}
}


// #pragma mark - SizeRow


SizeRow::SizeRow(SizeNode* node, bool canExpand)
	:
	BRow(),
	fNode(node),
	fCanExpand(canExpand),
	fChildrenLoaded(false)
{
}


bool
SizeRow::HasLatch() const
{
	return fCanExpand && !fNode->children.empty();
}


// #pragma mark - SizeListView


SizeListView::SizeListView(const char* name)
	:
	BColumnListView(name, B_NAVIGABLE, B_NO_BORDER, true),
	fFolderIcon(LoadTypeIcon("application/x-vnd.Be-directory")),
	fFileIcon(LoadTypeIcon("application/octet-stream"))
{
	// Actions such as Move to Trash work on one item at a time.
	SetSelectionMode(B_SINGLE_SELECTION_LIST);
	SetInvocationMessage(new BMessage(kMsgItemInvoked));
}


SizeListView::~SizeListView()
{
	// Remove the rows first, because they use the icons.
	Clear();
	delete fFolderIcon;
	delete fFileIcon;
}


SizeNode*
SizeListView::SelectedNode() const
{
	SizeRow* row = dynamic_cast<SizeRow*>(CurrentSelection());
	return row != NULL ? row->Node() : NULL;
}


void
SizeListView::RequestContextMenu()
{
	// The menu is opened through a message, because the list has not finished
	// handling the click and selecting the row yet.
	BPoint where;
	uint32 buttons;
	GetMouse(&where, &buttons, false);
	ConvertToScreen(&where);

	BMessage showMenu(kMsgShowContextMenu);
	showMenu.AddPoint("where", where);
	BMessenger(Window()).SendMessage(&showMenu);
}


void
SizeListView::AddClickableColumn(BColumn* column, int32 fieldIndex)
{
	// Without this, the column's MouseDown() is not called.
	column->SetWantsEvents(true);
	AddColumn(column, fieldIndex);
}


const BBitmap*
SizeListView::IconFor(const SizeNode* node) const
{
	return node->isFolder ? fFolderIcon : fFileIcon;
}


// #pragma mark - SizeTreeView


SizeTreeView::SizeTreeView(const char* name)
	:
	SizeListView(name),
	fRoot(NULL)
{
	// The numbers are the column's width, minimum width and maximum width.
	AddClickableColumn(new ClickableColumn<NameColumn>("Name",
		300, 80, 2000, B_TRUNCATE_MIDDLE), kTreeName);
	AddClickableColumn(new ClickableColumn<PercentColumn>("% of Parent",
		100, 50, 400, B_ALIGN_RIGHT), kTreePercent);
	AddClickableColumn(new ClickableColumn<BSizeColumn>("Size",
		85, 50, 300, B_ALIGN_RIGHT), kTreeSize);

	BColumn* allocatedColumn = new ClickableColumn<BSizeColumn>("Allocated",
		85, 50, 300, B_ALIGN_RIGHT);
	AddClickableColumn(allocatedColumn, kTreeAllocated);

	AddClickableColumn(new ClickableColumn<BIntegerColumn>("Items",
		80, 40, 300, B_ALIGN_RIGHT), kTreeItems);
	AddClickableColumn(new ClickableColumn<BIntegerColumn>("Files",
		80, 40, 300, B_ALIGN_RIGHT), kTreeFiles);
	AddClickableColumn(new ClickableColumn<BIntegerColumn>("Folders",
		80, 40, 300, B_ALIGN_RIGHT), kTreeFolders);
	AddClickableColumn(new ClickableColumn<BDateColumn>("Modified",
		150, 60, 400), kTreeModified);

	// Show the largest items first.
	SetSortColumn(allocatedColumn, false, false);
}


void
SizeTreeView::ExpandOrCollapse(BRow* row, bool expand)
{
	// The arrow keys can also call this for files and empty folders.
	SizeRow* sizeRow = dynamic_cast<SizeRow*>(row);
	if (sizeRow == NULL || !sizeRow->HasLatch())
		return;

	// Create the rows for the folder's contents the first time it is opened.
	if (expand && !sizeRow->AreChildrenLoaded()) {
		sizeRow->SetChildrenLoaded();
		SizeNode* folder = sizeRow->Node();
		for (size_t i = 0; i < folder->children.size(); i++) {
			SizeRow* childRow = new SizeRow(folder->children[i].get(), true);
			_FillRow(childRow);
			AddRow(childRow, sizeRow);
		}
	}

	BColumnListView::ExpandOrCollapse(row, expand);
}


void
SizeTreeView::SetRoot(SizeNode* root)
{
	Clear();
	fRoot = root;
	if (root == NULL)
		return;

	// Show the folder with its contents already visible.
	SizeRow* rootRow = new SizeRow(root, true);
	_FillRow(rootRow);
	AddRow(rootRow);
	ExpandOrCollapse(rootRow, true);
}


TreeState
SizeTreeView::GetState() const
{
	TreeState state;
	state.selected = SelectedNode();

	std::vector<SizeRow*> rows;
	_CollectRows(NULL, rows);
	for (size_t i = 0; i < rows.size(); i++) {
		if (rows[i]->IsExpanded())
			state.expanded.insert(rows[i]->Node());
	}

	return state;
}


void
SizeTreeView::RestoreState(const TreeState& state)
{
	_RestoreRows(NULL, state);
}


void
SizeTreeView::RemoveNode(const SizeNode* node)
{
	// Items in folders that were never expanded have no row.
	std::vector<SizeRow*> rows;
	_CollectRows(NULL, rows);
	for (size_t i = 0; i < rows.size(); i++) {
		if (rows[i]->Node() == node) {
			_DeleteRow(rows[i]);
			return;
		}
	}
}


void
SizeTreeView::RefreshAllRows()
{
	// Collect the rows first, because updating them can change their order.
	std::vector<SizeRow*> rows;
	_CollectRows(NULL, rows);

	// Set all new values before the list compares the rows with each other.
	for (size_t i = 0; i < rows.size(); i++)
		_FillRow(rows[i]);
	for (size_t i = 0; i < rows.size(); i++)
		UpdateRow(rows[i]);
}


// Puts the item's current values into the row. SetField() deletes the row's
// previous values.
void
SizeTreeView::_FillRow(SizeRow* row)
{
	SizeNode* node = row->Node();

	// The top row shows its full path and counts as the whole, even when it is
	// only a part of the scan.
	const bool isTopRow = node == fRoot;
	const std::string name = isTopRow ? node->FullPath() : DisplayName(node);
	const float percent = isTopRow ? 100.0f : node->PercentOfParent();

	row->SetField(new NameField(name.c_str(), IconFor(node)), kTreeName);
	row->SetField(new PercentField(percent), kTreePercent);
	row->SetField(new BSizeField(node->size), kTreeSize);
	row->SetField(new BSizeField(node->allocated), kTreeAllocated);
	row->SetField(new BIntegerField(ToInt32(node->ItemCount())), kTreeItems);
	row->SetField(new BIntegerField(ToInt32(node->fileCount)), kTreeFiles);
	row->SetField(new BIntegerField(ToInt32(node->folderCount)), kTreeFolders);
	row->SetField(new BDateField(&node->modified), kTreeModified);
}


// Opens the remembered folders below the given row, and selects the remembered
// item. NULL stands for the top of the tree.
void
SizeTreeView::_RestoreRows(BRow* parent, const TreeState& state)
{
	// List the rows first, because opening a folder adds rows to the tree.
	std::vector<SizeRow*> rows;
	for (int32 i = 0; i < CountRows(parent); i++) {
		SizeRow* row = dynamic_cast<SizeRow*>(RowAt(i, parent));
		if (row != NULL)
			rows.push_back(row);
	}

	for (size_t i = 0; i < rows.size(); i++) {
		if (state.expanded.count(rows[i]->Node()) > 0) {
			ExpandOrCollapse(rows[i], true);
			_RestoreRows(rows[i], state);
		}

		if (rows[i]->Node() == state.selected) {
			SetFocusRow(rows[i], true);
			ScrollTo(rows[i]);
		}
	}
}


// Lists all rows below the given one, or all rows if it is NULL.
void
SizeTreeView::_CollectRows(BRow* parent, std::vector<SizeRow*>& rows) const
{
	SizeTreeView* self = const_cast<SizeTreeView*>(this);
	const int32 count = CountRows(parent);
	for (int32 i = 0; i < count; i++) {
		SizeRow* row = dynamic_cast<SizeRow*>(self->RowAt(i, parent));
		if (row == NULL)
			continue;

		rows.push_back(row);
		_CollectRows(row, rows);
	}
}


// Removes and deletes a row. RemoveRow() leaves the rows below it alone, so
// those have to be deleted first.
void
SizeTreeView::_DeleteRow(BRow* row)
{
	while (CountRows(row) > 0)
		_DeleteRow(RowAt((int32)0, row));

	RemoveRow(row);
	delete row;
}


// #pragma mark - LargestFilesView


LargestFilesView::LargestFilesView(const char* name)
	:
	SizeListView(name)
{
	// The numbers are the column's width, minimum width and maximum width.
	AddClickableColumn(new ClickableColumn<NameColumn>("Name",
		300, 80, 2000, B_TRUNCATE_MIDDLE), kFileName);

	BColumn* sizeColumn = new ClickableColumn<BSizeColumn>("Size",
		85, 50, 300, B_ALIGN_RIGHT);
	AddClickableColumn(sizeColumn, kFileSize);

	AddClickableColumn(new ClickableColumn<BSizeColumn>("Allocated",
		85, 50, 300, B_ALIGN_RIGHT), kFileAllocated);
	AddClickableColumn(new ClickableColumn<BDateColumn>("Modified",
		150, 60, 400), kFileModified);
	AddClickableColumn(new ClickableColumn<BStringColumn>("Folder",
		400, 80, 4000, B_TRUNCATE_MIDDLE), kFileFolder);

	// Show the largest files first.
	SetSortColumn(sizeColumn, false, false);
}


void
LargestFilesView::SetRoot(SizeNode* root)
{
	Clear();
	if (root == NULL)
		return;

	LargestFilesQueue largest;
	CollectLargestFiles(root, largest);

	// Add one row per file. The list sorts them by itself.
	while (!largest.empty()) {
		SizeNode* node = largest.top();
		largest.pop();

		const std::string name = DisplayName(node);
		const std::string folderPath = node->parent->FullPath();

		SizeRow* row = new SizeRow(node, false);
		row->SetField(new NameField(name.c_str(), IconFor(node)), kFileName);
		row->SetField(new BSizeField(node->size), kFileSize);
		row->SetField(new BSizeField(node->allocated), kFileAllocated);
		row->SetField(new BDateField(&node->modified), kFileModified);
		row->SetField(new BStringField(folderPath.c_str()), kFileFolder);
		AddRow(row);
	}
}
