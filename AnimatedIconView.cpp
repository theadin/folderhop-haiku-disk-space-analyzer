#include "AnimatedIconView.h"

#include <ControlLook.h>
#include <GradientLinear.h>
#include <Message.h>
#include <Messenger.h>
#include <Shape.h>

#include <math.h>

#include <chrono>


static const uint32 kMsgNextFrame = 'nxfr';

// About 30 frames per second.
static const std::chrono::milliseconds kFrameTime(33);

// The shapes and colours below are the same as in tools/make-icon.js, which
// draws the real icon. Keep them in step. The picture is 64 x 64 units.
static const float kIconUnits = 64.0f;
static const float kOutlineWidth = 4.0f;

static const rgb_color kShadowColor = {0, 0, 0, 0x66};
static const rgb_color kOutlineColor = {0, 0, 0, 255};
static const rgb_color kFolderEdgeColor = {0xff, 0xf6, 0xdc, 255};
static const rgb_color kBarTopColor = {0xff, 0xff, 0xff, 0x99};

// One of the bars. The normal height is the one in the real icon.
struct Bar {
	float						left;
	float						normalHeight;
	float						secondsPerCycle;
	rgb_color					lightColor;
	rgb_color					darkColor;
};

static const Bar kBars[] = {
	{21, 13, 2.3f, {0xa6, 0xee, 0x8e, 255}, {0x2f, 0x9a, 0x35, 255}},
	{33, 22, 2.9f, {0xa9, 0xdc, 0xff, 255}, {0x1f, 0x63, 0xc8, 255}},
	{45, 33, 2.6f, {0xff, 0xb1, 0x99, 255}, {0xcf, 0x3a, 0x22, 255}}
};

static const float kBarWidth = 9.0f;
static const float kBarBottom = 59.0f;
static const float kBarTopHeight = 2.0f;

// The bars move between these heights.
static const float kLowestBar = 7.0f;
static const float kHighestBar = 37.0f;


// Draws one moment of the animation.
class IconPainter {
public:
	IconPainter(BView* view, float size, double seconds)
		:
		fView(view),
		fScale(size / kIconUnits),
		fSeconds(seconds)
	{
	}

	void Draw();

private:
	void _DrawFolder();
	void _DrawBars();
	float _BarHeight(const Bar& bar) const;
	void _MakeBarShape(BShape& shape, const Bar& bar, float height) const;

	void _Fill(BShape& shape, rgb_color color);
	void _Fill(BShape& shape, const BGradient& gradient);
	void _Outline(BShape& shape, rgb_color color, float width);

	// Converts a place in the icon to a place in the view.
	BPoint _At(float x, float y) const
	{
		return BPoint(x * fScale, y * fScale);
	}

private:
	BView*						fView;
	float						fScale;
	double						fSeconds;
};


void
IconPainter::Draw()
{
	fView->PushState();
	fView->SetDrawingMode(B_OP_ALPHA);
	fView->SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_OVERLAY);
	fView->SetLineMode(B_ROUND_CAP, B_ROUND_JOIN);
	_DrawFolder();
	_DrawBars();
	fView->PopState();
}


void
IconPainter::_DrawFolder()
{
	// The see-through shadow to the right.
	BShape shadow;
	shadow.MoveTo(_At(22, 61));
	shadow.LineTo(_At(56, 61));
	shadow.LineTo(_At(63, 54));
	shadow.LineTo(_At(63, 42));
	shadow.LineTo(_At(56, 34));
	shadow.LineTo(_At(22, 52));
	shadow.Close();
	_Fill(shadow, kShadowColor);

	// The back of the folder, with its tab.
	BShape back;
	back.MoveTo(_At(5, 17));
	back.BezierTo(_At(5, 15), _At(6, 14), _At(8, 13.8f));
	back.LineTo(_At(21, 12));
	back.BezierTo(_At(23, 11.8f), _At(24, 12.5f), _At(25, 14));
	back.LineTo(_At(27, 16.5f));
	back.LineTo(_At(51, 13.2f));
	back.BezierTo(_At(53, 13), _At(54, 14), _At(54, 16));
	back.LineTo(_At(54, 46));
	back.LineTo(_At(8, 52));
	back.Close();
	BGradientLinear backGradient(_At(6, 12), _At(54, 50));
	backGradient.AddColor((rgb_color){0xe0, 0xa5, 0x58, 255}, 0);
	backGradient.AddColor((rgb_color){0xa5, 0x66, 0x2a, 255}, 255);
	_Outline(back, kOutlineColor, kOutlineWidth);
	_Fill(back, backGradient);

	// The front of the folder.
	BShape front;
	front.MoveTo(_At(3, 26));
	front.BezierTo(_At(3, 24), _At(4, 23), _At(6, 22.7f));
	front.LineTo(_At(55, 17));
	front.BezierTo(_At(57, 16.8f), _At(58, 18), _At(57.8f, 20));
	front.LineTo(_At(55, 46.5f));
	front.BezierTo(_At(54.8f, 48.5f), _At(54, 49.5f), _At(52, 49.8f));
	front.LineTo(_At(10, 56));
	front.BezierTo(_At(8, 56.2f), _At(7, 55), _At(6.7f, 53));
	front.Close();
	BGradientLinear frontGradient(_At(6, 20), _At(52, 56));
	frontGradient.AddColor((rgb_color){0xff, 0xe9, 0xb8, 255}, 0);
	frontGradient.AddColor((rgb_color){0xf8, 0xc8, 0x78, 255}, 110);
	frontGradient.AddColor((rgb_color){0xd9, 0x91, 0x3f, 255}, 255);
	_Outline(front, kOutlineColor, kOutlineWidth);
	_Fill(front, frontGradient);

	// The light on the upper edge of the front.
	BShape edge;
	edge.MoveTo(_At(4.5f, 25.5f));
	edge.BezierTo(_At(4.7f, 24.5f), _At(5.3f, 24), _At(6.3f, 23.9f));
	edge.LineTo(_At(55, 18.2f));
	_Outline(edge, kFolderEdgeColor, 1);
}


void
IconPainter::_DrawBars()
{
	const size_t barCount = sizeof(kBars) / sizeof(kBars[0]);

	// All outlines first, so that they do not cover a neighbouring bar.
	for (size_t i = 0; i < barCount; i++) {
		BShape shape;
		_MakeBarShape(shape, kBars[i], _BarHeight(kBars[i]));
		_Outline(shape, kOutlineColor, kOutlineWidth);
	}

	for (size_t i = 0; i < barCount; i++) {
		const Bar& bar = kBars[i];
		const float height = _BarHeight(bar);

		// The bar itself, with the light from the left.
		BShape shape;
		_MakeBarShape(shape, bar, height);
		BGradientLinear gradient(_At(bar.left, 0), _At(bar.left + kBarWidth, 0));
		gradient.AddColor(bar.lightColor, 0);
		gradient.AddColor(bar.darkColor, 255);
		_Fill(shape, gradient);

		// The light strip on top of the bar.
		const float top = kBarBottom - height;
		BShape strip;
		strip.MoveTo(_At(bar.left, top));
		strip.LineTo(_At(bar.left + kBarWidth, top));
		strip.LineTo(_At(bar.left + kBarWidth, top + kBarTopHeight));
		strip.LineTo(_At(bar.left, top + kBarTopHeight));
		strip.Close();
		_Fill(strip, kBarTopColor);
	}
}


// The height of a bar at this moment. It follows a sine wave, so the bar slows
// down before it turns around.
float
IconPainter::_BarHeight(const Bar& bar) const
{
	const float middle = (kLowestBar + kHighestBar) / 2;
	const float reach = (kHighestBar - kLowestBar) / 2;

	// Start the wave where the bar has its normal height, so that the animation
	// begins with the real icon.
	const double startAngle = asin((bar.normalHeight - middle) / reach);
	const double angle = startAngle + 2 * M_PI * fSeconds / bar.secondsPerCycle;
	return middle + reach * (float)sin(angle);
}


void
IconPainter::_MakeBarShape(BShape& shape, const Bar& bar, float height) const
{
	const float right = bar.left + kBarWidth;
	shape.MoveTo(_At(bar.left, kBarBottom - height));
	shape.LineTo(_At(right, kBarBottom - height));
	shape.LineTo(_At(right, kBarBottom));
	shape.LineTo(_At(bar.left, kBarBottom));
	shape.Close();
}


void
IconPainter::_Fill(BShape& shape, rgb_color color)
{
	// Shapes are drawn from the position of the pen.
	fView->SetHighColor(color);
	fView->MovePenTo(B_ORIGIN);
	fView->FillShape(&shape);
}


void
IconPainter::_Fill(BShape& shape, const BGradient& gradient)
{
	fView->MovePenTo(B_ORIGIN);
	fView->FillShape(&shape, gradient);
}


void
IconPainter::_Outline(BShape& shape, rgb_color color, float width)
{
	fView->SetHighColor(color);
	fView->SetPenSize(width * fScale);
	fView->MovePenTo(B_ORIGIN);
	fView->StrokeShape(&shape);
}


// #pragma mark - AnimatedIconView


AnimatedIconView::AnimatedIconView(int32 size)
	:
	BView("animated icon", B_WILL_DRAW),
	fFrameView(NULL),
	fStartTime(system_time()),
	fIsStopping(false),
	fIsFramePending(false)
{
	// Draw() covers the whole view, so the background is not cleared first.
	// That would make the picture flicker.
	SetViewColor(B_TRANSPARENT_COLOR);

	// Make the picture fit the user's font size.
	const BSize scaledSize = BControlLook::ComposeIconSize(size);
	SetExplicitSize(scaledSize);

	// Create the bitmap in which each frame is drawn.
	fFrame.reset(new BBitmap(BRect(B_ORIGIN, scaledSize),
		B_BITMAP_ACCEPTS_VIEWS, B_RGB32));
	if (fFrame->InitCheck() == B_OK) {
		fFrameView = new BView(fFrame->Bounds(), "frame", B_FOLLOW_NONE,
			B_WILL_DRAW | B_SUBPIXEL_PRECISE);
		fFrame->AddChild(fFrameView);
	}
}


AnimatedIconView::~AnimatedIconView()
{
	_StopClock();
}


void
AnimatedIconView::AttachedToWindow()
{
	BView::AttachedToWindow();
	fStartTime = system_time();
	_StartClock();
}


void
AnimatedIconView::DetachedFromWindow()
{
	_StopClock();
	BView::DetachedFromWindow();
}


void
AnimatedIconView::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgNextFrame:
			fIsFramePending = false;
			Invalidate();
			break;

		default:
			BView::MessageReceived(message);
			break;
	}
}


void
AnimatedIconView::Draw(BRect updateRect)
{
	if (fFrameView == NULL || !fFrame->Lock())
		return;

	// Draw the frame on the background colour of the window.
	fFrameView->SetHighColor(ui_color(B_PANEL_BACKGROUND_COLOR));
	fFrameView->FillRect(fFrameView->Bounds());
	const double seconds = (system_time() - fStartTime) / 1000000.0;
	IconPainter(fFrameView, fFrame->Bounds().Width() + 1, seconds).Draw();

	// Wait until the frame is finished, then show it.
	fFrameView->Sync();
	fFrame->Unlock();
	DrawBitmap(fFrame.get(), B_ORIGIN);
}


void
AnimatedIconView::_StartClock()
{
	_StopClock();
	fIsStopping = false;
	fIsFramePending = false;
	fClock = std::thread(&AnimatedIconView::_RunClock, this, BMessenger(this));
}


void
AnimatedIconView::_StopClock()
{
	if (!fClock.joinable())
		return;

	// Wake the thread up, and wait until it has ended.
	{
		std::lock_guard<std::mutex> lock(fClockLock);
		fIsStopping = true;
	}
	fClockStop.notify_all();
	fClock.join();
}


// Runs in its own thread, and asks for a new frame again and again.
void
AnimatedIconView::_RunClock(BMessenger target)
{
	std::unique_lock<std::mutex> lock(fClockLock);
	while (!fClockStop.wait_for(lock, kFrameTime,
			[this] { return fIsStopping; })) {
		// Skip this frame if the previous one is not drawn yet.
		if (fIsFramePending.exchange(true))
			continue;

		// Send without waiting, because the window may already be waiting for
		// this thread to end.
		BMessage nextFrame(kMsgNextFrame);
		if (target.SendMessage(&nextFrame, (BHandler*)NULL, 0) != B_OK)
			fIsFramePending = false;
	}
}
