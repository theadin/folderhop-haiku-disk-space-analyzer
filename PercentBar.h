#ifndef PERCENT_BAR_H
#define PERCENT_BAR_H

#include <View.h>

// Draws a bar that is filled up to the given percentage, with a frame around it.
// Used by the "% of Parent" column and by PercentBar.
void DrawPercentBar(BView* view, BRect frame, float percent);


// A bar with the percentage on top, for showing how full a drive is.
class PercentBar : public BView {
public:
								PercentBar(const char* name);

	virtual	void				Draw(BRect updateRect);

	// Shows a percentage from 0 to 100. A negative value shows nothing.
			void				SetPercent(float percent);

private:
			float				fPercent;
};

#endif	// PERCENT_BAR_H
