# План разработки

План ориентировочный. Порядок и объединение пунктов можно менять по результатам обсуждения. Единица работы — согласованный функциональный блок; внутри него можно самостоятельно изменять необходимые классы и файлы. Список не разрешает переходить к следующим блокам без поручения.

- [x] Object: дерево, владение, создание и уничтожение — реализация принята.
- [x] Event: минимальная диспетчеризация и контракт удаления — исходная реализация принята; упрощение API до callback/context и адаптеров методов принято.
- [x] Foundation: базовые графические типы, математика и геометрия объектов — реализация принята.
- [x] Style: компактное хранение, shared/local, селекторы, части, состояния, приоритеты, наследование и defaults — реализация принята.
- [x] DrawBuffer: представление пиксельной памяти — реализация принята.
- [x] Draw: первые примитивы и выбор границы заимствования алгоритмов LVGL — первый блок принят (fill, осевые линии, Layer/tasks, scalar renderer).
- [x] RGB565 render target с выбором RGB888/RGB565 при сборке, SDL и partial Display — реализация принята.
- [x] Display: обход дерева, clipping, инвалидация и синхронный direct-mode вывод — реализация принята; переход на DisplayOutput принят.
- [x] SDL: первый графический пример и опциональный драйвер окна — реализация принята.
- [x] Label + FreeType: UTF-8, Wrap/Clip, измерение и A8-глифы через draw tasks — реализация принята.
- [x] Pointer input + Button: SDL-мышь, события/состояния, безопасное удаление цели и разделение SDL-вывода/ввода и общий интерфейс EventLoop — реализация принята.
- [x] Image из памяти: borrowed DrawBuffer, RGB888/XRGB8888/ARGB8888, native-size center, clipping, opacity, draw task и software renderer — реализация принята. PNG/файлы и трансформации не входят в блок.
- [x] PNG из файла и памяти через libpng в owned DrawBuffer, PNG-значок в примере Button — реализация принята.
- [x] Растровые шрифты LVGL — реализация принята: cmap, кернинг, plain/RLE, A8; данные Montserrat 28 compressed только в SDL-примере.
- [ ] Image: трансформации и recolor — отложены до отдельного задания.
- [x] Первый эксперимент Python/SWIG: генерация из заголовков, Object/Button/Label, геометрия, UTF-8, Python-наследование и удержание дерева — принят.
- [x] Python Button: SDL-окно/мышь, local styles, Font/PNG, Python callbacks, stop/вложенность/исключения, удержание ресурсов — реализация принята.
- [x] Python: destroy(), native-delete invalidation, общая запись жизни и проверка аргументов — реализация принята.
- [x] Python: generated new → MemoryError, shared Style и виртуальные on_event/on_draw для Object/виджетов — реализация принята. Указательные свойства, overrides драйверов и borrowed text/image tasks из Python не входят в текущий блок.
- [x] Layout + Flex: padding/gaps, row/column, wrap/reverse, alignment/grow, пересчёт дерева, content/percent sizing; визуальные SDL-примеры C++/Python — реализация принята.
- [x] Grid: fixed/CONTENT/FR tracks, spans, alignment/Stretch, shared/local styles и визуальный SDL-пример C++ — реализация принята; subgrid/RTL и Python-владение шаблонами не входят в блок.
- [x] Scrolling: bounded container offsets, drag/SDL wheel, ancestor selection, scroll events, auto scrollbars, C++/Python SDL-примеры — реализация принята. Inertia/elastic/snap, RTL, scroll-to-view и прокрутка собственного рисунка виджета были отложены; focus reveal добавлен с клавиатурой, intrinsic scrolling — для Table.
- [x] Draw: скруглённые прямоугольники и границы — реализация принята; AA4 LVGL, стороны/opacity/BorderPost, учёт границы в content geometry, SDL-примеры C++/Python. ClipCorner, тени и градиенты не входят в блок.
- [x] Slider — реализация принята: одно значение, int32 range/reverse, Auto/Horizontal/Vertical, Main/Indicator/Knob, pointer capture/scroll chain, ValueChanged и SDL-примеры C++/Python. Range с двумя ручками, Symmetrical, RTL и encoder отложены.
- [x] Switch — реализация принята: State::Checked, переключение при Released без scrolling, ValueChanged, Auto/Horizontal/Vertical, Main/Indicator/Knob, signed knob padding, SDL-примеры C++/Python. Анимации, RTL, encoder и темы отложены.
- [x] Клавиатура — реализация принята: Group, KeyboardInput, SDL-драйвер, Tab/Shift+Tab, Enter/Escape, стрелки Slider/Switch, focus scrolling и обновлённые C++/Python-примеры. Encoder, long-press таймеры и text input/IME не входят в блок.
- [x] Dropdown — реализация принята: UTF-8 options, выбор, список у корня экрана, pointer/keyboard, Enter/Escape, ValueChanged, SDL-примеры C++/Python. Анимации, RTL, encoder и custom symbols не входят в блок.
- [x] Textarea + SDL text input — реализация принята: одна строка UTF-8, курсор, вставка/удаление, Home/End, pointer positioning, ValueChanged/Ready и SDL-примеры C++/Python. Multiline, selection, password, clipboard, blink и IME preedit не входят в блок.
- [x] Textarea multiline + password — реализация принята: перенос строк, Enter/Up/Down, вертикальный показ курсора, маска по Unicode-символам.
- [ ] Textarea: выделение текста и операции над выделением.
- [ ] Textarea: clipboard copy/cut/paste и платформенные shortcuts.
- [ ] Textarea: placeholder.
- [ ] Textarea: accepted-chars, max-length и обработчик Insert/замены ввода.
- [ ] Textarea: мигание курсора — после timers/animations.
- [ ] Textarea password: настраиваемый символ маски и временный показ последнего символа — после timers.
- [ ] Textarea: IME preedit/composition и позиционирование системного окна ввода.
- [ ] Textarea: RTL/Bidi, shaping и перемещение по grapheme clusters.
- [ ] Textarea: ручная прокрутка собственного текста мышью/колесом и scrollbar.
- [x] Spinbox — реализация принята: наследование Textarea, int32 value/range, 1..10 цифр и decimal point, шаг разряда, rollover/zero crossing LVGL, pointer/keyboard, SDL-примеры C++/Python. Encoder и свободный ввод числовой строки отложены.
- [x] Table — реализация принята: строки/столбцы, wrap/crop/merge-right, Items и индивидуальные стили/отступы, данные ячеек, custom drawing, pointer/keyboard, set_selected_cell с показом в viewport, SDL-примеры C++/Python. RTL, encoder, анимации и редактирование ячеек не входят в блок.
- [x] Экранная Keyboard — реализация принята: геометрия Buttonmatrix без отдельных объектов клавиш, английский lower/upper, Special/Number и User1..User4, копируемый KeyboardMap, Textarea binding с безопасным detach, pointer/keyboard, стили Items, SDL-примеры C++/Python с русской раскладкой. Popovers, autorepeat, RTL/Bidi и encoder отложены.
- [x] Градиенты — реализация принята: осевые/линейные/радиальные/конические, stops/opacity, Pad/Repeat/Reflect, стили частей/ячеек, копируемые draw descriptors, SDL-примеры C++/Python.
- [x] Draw: наклонные линии — реализация принята; маски/AA/коррекция толщины LVGL, clipping, opacity, SDL-примеры C++/Python; C++ polyline одной задачей и ARM-сравнение с отдельными отрезками. Пунктир и круглые окончания не входят в блок.
- [x] Extra Spectrum — реализация принята: адаптация Brass, polyline, заполнение, peak hold/decay/scroll, стили частей, SDL-пример в extra/examples. FFT и Python binding не входят в блок.
- [x] Extra Waterfall — реализация принята: двойной кольцевой буфер Brass, палитра, дробный сдвиг истории, retune gate, SDL-пример в extra/examples. FFT и Python binding не входят в блок.
- [x] Timers — реализация принята: TimerScheduler/Timer в src/core, RAII, период/повторы/pause/resume/ready/reset, SDL-пример. Python bindings и animations не входят в блок.
- [x] Сборка: независимые опции FreeType/PNG — реализация принята; bitmap fonts и RAM images сохраняются без внешних декодеров.
- [x] Display partial — реализация принята: независимый размер экрана, полосы по ёмкости буфера, явный buffer_origin в flush, SDL-пример без FreeType/PNG. Async/DMA и двойная буферизация не входят в блок.
- [ ] Отдельные последующие блоки: animations, encoder, графические layers/group opacity. Image transforms/recolor отмечены выше.
- [ ] Остальные подсистемы по REQUIREMENTS.md — отдельными согласованными задачами.

## Первое задание (только после явного разрешения)

Реализовать исключительно Object и дерево объектов. Предпочтительный кандидат — интрузивный двусвязный список детей; окончательное представление согласовать с разработчиком перед реализацией. Определить владение, допустимый способ создания и удаления, обход, изменение порядка детей, запрет копирования и перемещения. Не вводить события, геометрию, стили, Display, renderer или allocator framework.

Ожидаемые файлы: src/core/object.hpp, src/core/object.cpp, при необходимости src/lacon.hpp, корневой CMakeLists.txt и examples/object_tree/main.cpp. Пример показывает создание дерева, обход и удаление родителя с детьми. Одна итоговая сборка и запуск. Не добавлять другие компоненты. Представить код для ручного ревью и остановиться.
