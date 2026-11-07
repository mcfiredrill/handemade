//#include <stdio.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/Xatom.h>

int main(int argc, char *argv[]) {
  Display *d = XOpenDisplay(NULL);
  int screen = DefaultScreen(d);
  Window root = RootWindow(d, screen);

  XSetWindowAttributes attrs;
  attrs.event_mask = ExposureMask | KeyPressMask;
  attrs.border_pixel = BlackPixel(d, screen);
  attrs.background_pixel = WhitePixel(d, screen);

  Window message_box = XCreateWindow(
    d,
    root,
    100,
    100,
    300,
    100,
    1,
    CopyFromParent,
    CopyFromParent,
    CopyFromParent,
    CWBackPixel | CWBorderPixel | CWEventMask,
    &attrs
  );

  XStoreName(d, message_box, "Message Box");

  // atoms
  Atom wm = XInternAtom(d, "_NET_WM_WINDOW_TYPE", False);
  Atom utility = XInternAtom(d, "_NET_WIM_WINDOW_TYPE_UTILITY", False);
  XChangeProperty(
    d,
    message_box,
    wm,
    XA_ATOM,
    32,
    PropModeReplace,
    (unsigned char*)&utility,
    1
  );


  XMapWindow(d, message_box);

  XEvent event;
  int done = 0;
  while(!done) {
    XNextEvent(d, &event);
    switch (event.type) {
      case Expose: {
        break;
      }
      case KeyPress: {
        KeySym key = XLookupKeysym(&event.xkey, 0);
        if (key == XK_Return || key == XK_Escape) {
          done = 1;
        }
     }
    }
  }

  //return 0;
}
