"""Shared SDL launch code for visual examples; scene ownership stays with callers."""
import argparse
import time
import lacon as ui


def require(ok):
    if not ok:
        raise RuntimeError('Lacon operation failed')


def parse_options(description):
    parser = argparse.ArgumentParser(description=description)
    parser.add_argument('font', help='TrueType/OpenType font')
    parser.add_argument('--frames', type=int, default=0,
                        help='0: until close/Escape; otherwise stop after this many frames')
    args = parser.parse_args()
    if not 0 <= args.frames <= 1000000:
        parser.error('--frames must be between 0 and 1000000')
    if not hasattr(ui, 'SdlWindow'):
        parser.error('configure with LACON_BUILD_PYTHON=ON and LACON_BUILD_SDL_EXAMPLE=ON')
    return args


def run(root, title, width, height, frame_limit=0):
    # Reverse destruction order: loop, input, Display, output, buffer.
    with ui.DrawBuffer() as buffer:
        require(buffer.allocate(width, height, ui.ColorFormat_XRGB8888))
        with ui.SdlWindow(title, width, height) as output:
            require(output.valid())
            with ui.Display(root, buffer, output) as display:
                require(display.valid())
                with ui.SdlPointerInput(display) as pointer:
                    require(pointer.valid())
                    with ui.SdlEventLoop(output, pointer) as events:
                        require(events.valid())
                        frames = 0
                        while events.poll():
                            require(display.refresh())
                            require(output.present())
                            frames += 1
                            if frame_limit and frames >= frame_limit:
                                break
                            time.sleep(0.016)
