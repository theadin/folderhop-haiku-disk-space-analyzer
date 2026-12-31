#ifndef ANIMATED_ICON_VIEW_H
#define ANIMATED_ICON_VIEW_H

#include <Bitmap.h>
#include <Messenger.h>
#include <View.h>

#include <atomic>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <thread>

// The program's icon, with the three bars in front of the folder rising and
// falling. It moves as long as it is in a window.
class AnimatedIconView : public BView {
public:
	// The size is the side of the picture for the standard font size.
								AnimatedIconView(int32 size);
	virtual						~AnimatedIconView();

	virtual	void				AttachedToWindow();
	virtual	void				DetachedFromWindow();
	virtual	void				MessageReceived(BMessage* message);
	virtual	void				Draw(BRect updateRect);

private:
			void				_StartClock();
			void				_StopClock();
			void				_RunClock(BMessenger target);

private:
	// Each frame is drawn into this bitmap first, so that the screen never
	// shows half of one. The view belongs to the bitmap.
			std::unique_ptr<BBitmap> fFrame;
			BView*				fFrameView;
			bigtime_t			fStartTime;

	// The thread that asks for the next frame. Haiku's own timers are too slow
	// for a smooth movement.
			std::thread			fClock;
			std::mutex			fClockLock;
			std::condition_variable fClockStop;
			bool				fIsStopping;

	// Whether a frame was asked for but is not drawn yet. This keeps a busy
	// window from collecting them.
			std::atomic<bool>	fIsFramePending;
};

#endif	// ANIMATED_ICON_VIEW_H
