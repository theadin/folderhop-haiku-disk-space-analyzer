#ifndef SIZE_LIST_VIEWS_H
#define SIZE_LIST_VIEWS_H

#include <ColumnListView.h>
#include <ColumnTypes.h>

#include <set>
#include <vector>

class BBitmap;
class SizeNode;

// A row that shows one file or folder. It only points to the SizeNode, so the
// row must be removed before the node is deleted.
class SizeRow : public BRow {
public:
								SizeRow(SizeNode* node, bool canExpand);

	// Shows the expander arrow for folders, even before the rows for their
	// contents have been created.
	virtual	bool				HasLatch() const;

			SizeNode*			Node() const { return fNode; }
			bool				AreChildrenLoaded() const
									{ return fChildrenLoaded; }
			void				SetChildrenLoaded() { fChildrenLoaded = true; }

private:
			SizeNode*			fNode;
			bool				fCanExpand;
			bool				fChildrenLoaded;
};


// What the tree and the list of largest files have in common: icons,
// selection, and the right-click menu.
class SizeListView : public BColumnListView {
public:
								SizeListView(const char* name);
	virtual						~SizeListView();

	// The selected item, or NULL if nothing is selected.
			SizeNode*			SelectedNode() const;

	// Tells the window to open the right-click menu at the mouse position.
			void				RequestContextMenu();

protected:
	// Adds a column that reacts to right-clicks.
			void				AddClickableColumn(BColumn* column,
									int32 fieldIndex);

	// The icon for files or folders. May be NULL.
			const BBitmap*		IconFor(const SizeNode* node) const;

private:
			BBitmap*			fFolderIcon;
			BBitmap*			fFileIcon;
};


// Which folders are open in the tree, and which item is selected. It is used to
// return to an earlier view. The pointers are only compared, never followed,
// because an item may have been moved to the Trash in the meantime.
struct TreeState {
	std::set<const SizeNode*>	expanded;
	const SizeNode*				selected;
};


// The folder tree. Rows are created only when their folder is expanded, which
// keeps drives with millions of files fast.
class SizeTreeView : public SizeListView {
public:
								SizeTreeView(const char* name);

	virtual	void				ExpandOrCollapse(BRow* row, bool expand);

	// Shows a folder with everything in it: the whole scan, or a part of it.
	// The view does not own the nodes.
			void				SetRoot(SizeNode* root);

	// Remembers which folders are open, and opens them again after SetRoot().
			TreeState			GetState() const;
			void				RestoreState(const TreeState& state);

	// Removes the row of an item, if it has one. Call this before the item
	// is deleted.
			void				RemoveNode(const SizeNode* node);

	// Updates all numbers after the totals have changed.
			void				RefreshAllRows();

private:
			void				_FillRow(SizeRow* row);
			void				_RestoreRows(BRow* parent,
									const TreeState& state);
			void				_CollectRows(BRow* parent,
									std::vector<SizeRow*>& rows) const;
			void				_DeleteRow(BRow* row);

private:
			SizeNode*			fRoot;
};


// The flat list of the largest files.
class LargestFilesView : public SizeListView {
public:
								LargestFilesView(const char* name);

	// Finds and shows the largest files below the given folder.
			void				SetRoot(SizeNode* root);
};

#endif	// SIZE_LIST_VIEWS_H
