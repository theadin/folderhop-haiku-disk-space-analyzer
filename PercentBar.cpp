#include "PercentBar.h"

#include <Font.h>
#include <InterfaceDefs.h>
#include <Size.h>

#include <math.h>
#include <stdio.h>

#include <algorithm>


// The space above and below the number, and to the right of it, in pixels.
static const float kVerticalPadding = 2.0f;
static const float kTextMargin = 8.0f;


// Returns the colour halfway between two colours.
static rgb_color
AverageColor(rgb_color first, rgb_color second)
{
	rgb_color average;
	average.red = (uint8)((first.red + second.red) / 2);
	average.green = (uint8)((first.green + second.green) / 2);
	average.blue = (uint8)((first.blue + second.blue) / 2);
	average.alpha = 255;
	return average;
}


void
DrawPercentBar(BView* view, BRect frame, float percent)
{
	if (!frame.IsValid())
		return;

	// Keep the bar inside its frame, whatever the value is.
	percent = std::min(std::max(percent, 0.0f), 100.0f);

	// Draw the filled part first, then the frame around the whole bar. The
	// softened colour keeps a number on top readable.
	view->PushState();
	BRect filled = frame;
	filled.right = frame.left + floorf(frame.Width() * percent / 100.0f);
	view->SetHighColor(AverageColor(ui_color(B_LIST_BACKGROUND_COLOR),
		ui_color(B_STATUS_BAR_COLOR)));
	view->FillRect(filled);
	view->SetHighColor(tint_color(ui_color(B_LIST_BACKGROUND_COLOR),
		B_DARKEN_2_TINT));
	view->StrokeRect(frame);
	view->PopState();
}


PercentBar::PercentBar(const char* name)
	:
	BView(name, B_WILL_DRAW | B_FULL_UPDATE_ON_RESIZE),
	fPercent(-1.0f)
{
	// Use the same background as the window around it.
	SetViewUIColor(B_PANEL_BACKGROUND_COLOR);

	// Make the bar fit the user's font size.
	font_height height;
	be_plain_font->GetHeight(&height);
	const float barHeight
		= ceilf(height.ascent + height.descent) + 2 * kVerticalPadding;
	const float textWidth = ceilf(be_plain_font->StringWidth("100.0 %"));

	// In a narrow window the bar can shrink until the number just fits.
	SetExplicitMinSize(BSize(textWidth + 2 * kTextMargin, barHeight));
	SetExplicitPreferredSize(BSize(textWidth * 4, barHeight));
	SetExplicitMaxSize(BSize(textWidth * 4, barHeight));
}


void
PercentBar::Draw(BRect updateRect)
{
	if (fPercent < 0.0f)
		return;

	// Give the bar the background of the lists, so that it looks the same as
	// the bars in the "% of Parent" column.
	const BRect frame = Bounds();
	SetHighUIColor(B_LIST_BACKGROUND_COLOR);
	FillRect(frame);
	DrawPercentBar(this, frame, fPercent);

	// Write the number on top, on the right and vertically centred.
	char text[32];
	snprintf(text, sizeof(text), "%.1f %%", fPercent);
	font_height height;
	GetFontHeight(&height);
	const float baseline = floorf(frame.top
		+ (frame.Height() + height.ascent - height.descent) / 2);
	SetHighUIColor(B_LIST_ITEM_TEXT_COLOR);
	SetDrawingMode(B_OP_OVER);
	DrawString(text,
		BPoint(frame.right - kTextMargin - StringWidth(text), baseline));
	SetDrawingMode(B_OP_COPY);
}


void
PercentBar::SetPercent(float percent)
{
	fPercent = std::min(percent, 100.0f);
	Invalidate();
}
