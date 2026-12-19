# Что имеем

У меня есть Kubuntu 20.04. KDE Plasma Version: 5.18.8;
KDE Frameworks Version: 5.68.0;
Qt Version: 5.12.8;
Kernel Version: 5.15.0-139-generic;
OS Type: 64 Bit.

Я пользуюсь KDE Activities System, у меня на компе заведено их несколько.
Сейчас я переключаюсь между ними с помощью горячих клавиш.
Но я хочу добавить свой способ переключения между ними.

# Objective

Необходимо разработать менеджера activites.

## Описание состояний, событий, реакций и переходов между состояними

Диаграмма состояний: <https://app.diagrams.net/#G1F-5hdp41FtpyDoDolGEKLeYE5D9svGGM#%7B%22pageId%22%3A%22DSpSqoLdwKRXMDxOR0ol%22%7D>

Когда я нажимаю комбинацию горячих клавиш (windows + `~`):
    * я перехожу в состояние "всё нажато";
    * и при этом:
        * я должен увидеть по центру монитора визуальный компонент "список activities"
            * менеджер берёт "массив activities" и отображает список именно в том порядке, в котором они последний раз были активны.
            * и фокус в визуальном компоненте предварительно выделяет второе activity (не первое)
                * потому что первое — это текущее активное activity.
        * не происходит переключения на выбранное activity.

Когда я нахожусь в состоянии "всё нажато":
    * 1) и когда я отпускаю клавишу `~`, но при этом клавиша windows остаётся нажатой:
        * я перехожу в состояние "нажата windows only";
        * и при этом:
            * визуальный компонент "список activities" не пропадает с экрана,
            * не происходит переключения на выбранное activity.
    * 2) и когда я отпускаю комбинацию горячих клавиш (отжимаю всё):
        * то перехожу в состояние "всё отжато";
        * происходит реакция `on_release` (релиз всех кнопок):
            * я должен увидеть исчезновение компонента "список activities"
            * должно произойти пересортировка "массива activities"
            * должно произойти переключение на выбранное activity

Когда я нахожусь в состоянии "нажата windows only":
    * 1) и если я нажимаю клавишу `~`:
        * то я перехожу в состоянии "всё нажато";
        * и при этом:
            * визуальный компонент "список activities" не пропадает с экрана
            * происходит смена подсвечивания текущей activitiy в этом компоненте
                * то есть каждое нажатие `~` смещает выделение на одну позицию вправо.
            * не происходит переключения на выбранное activity
            * не происходит пересортировки "массива activities"
    * 2) и когда я отпускаю комбинацию горячих клавиш (отжимаю всё):
        * то перехожу в состояние "всё отжато";
        * и при этом:
            * происходит реакция `on_release` (релиз всех кнопок)

## Что значит "переключение на activity"
Это фактическая смена activity, перерисовка окон и интерфейса операционной системы.

## Как показывать компонент "список activities":
* по центру монитора - у меня их три (screens), надо показать на том, который KDE знает под номером 2
* на всех desktop (у меня их 9, надо показать на всех, я точно увижу на том, на котором нахожусь)

## что содержит список activites:
* квадратные иконки размера 50x50 расположенные в горизонтальный ряд - каждая иконка соответствует элементу массива activites и представляет отображение activity
* рамка вокруг иконки, фокус - представляет отображение той activity, на которое произойдёт переключение после релиза всех кнопок
* поле текста под списком в одну строку без переносов, общее на всю ширину ряда иконок
    * в поле текста отображается имя, название activity, на котором находится фокус в данный момент.
    * оно меняет своё содержимое, когда фокус смещается вправо.

## Что такое "массив activities" и как происходит его пересортировка:
* это Most Recently Used, MRU-массив
* массив хранится в памяти менеджера activites и его порядок отражает обратную хронологию активации: самое свежее — первое.
    * Если в терминологии Windows: он хранит хендлы activites в порядке их Z-order с поправкой на историю активации.
* персортировка работает так:
    * по времени последнего использования (Most Recently Used, MRU-массив).
    * при пересортировке - выделенное окно получает фокус и перемещается в начало MRU-массива.

## Особенность реализации

### про организацию кода
Код необходимо организовать так, чтобы придерживаться SRP и других паттернов проектирования, подходящих под задачу.
То есть если мне в будущем понадобится поменять, например, состав реакции `on_release`, чтобы я мог
это сделать не меняя во многих местах сразу, а, например, просто закомментировав одну строку,
и добавив другую одну строку с именем другой функции, которую я просто дописал в другом месте.

### про горячие клавиши
Здесь выбраны горячие клавиши windows + `~`, т.е. клавиша, на которой написаны символы ё и тильда.
Т.е. независимо от раскладки и регистра должна срабатывать эта комбинация глобально в любой программе.

Коды клавиши для понимания, полученные командой `xev`, когда я нажимаю комбинацию и отпускаю её в английской раскладке:
```
KeyPress event, serial 41, synthetic NO, window 0x9400001,
    root 0x1e7, subw 0x0, time 14861229, (101,95), root:(2661,132),
    state 0x0, keycode 133 (keysym 0xffeb, Super_L), same_screen YES,
    XLookupString gives 0 bytes:
    XmbLookupString gives 0 bytes:
    XFilterEvent returns: False

KeyPress event, serial 41, synthetic NO, window 0x9400001,
    root 0x1e7, subw 0x0, time 14861557, (101,95), root:(2661,132),
    state 0x40, keycode 49 (keysym 0x60, grave), same_screen YES,
    XLookupString gives 1 bytes: (60) "`"
    XmbLookupString gives 1 bytes: (60) "`"
    XFilterEvent returns: False

KeyRelease event, serial 41, synthetic NO, window 0x9400001,
    root 0x1e7, subw 0x0, time 14861677, (101,95), root:(2661,132),
    state 0x40, keycode 49 (keysym 0x60, grave), same_screen YES,
    XLookupString gives 1 bytes: (60) "`"
    XFilterEvent returns: False

KeyRelease event, serial 41, synthetic NO, window 0x9400001,
    root 0x1e7, subw 0x0, time 14861813, (101,95), root:(2661,132),
    state 0x40, keycode 133 (keysym 0xffeb, Super_L), same_screen YES,
    XLookupString gives 0 bytes:
    XFilterEvent returns: False
```

Те же нажатия в русской раскладке:
```
KeyPress event, serial 41, synthetic NO, window 0x9400001,
    root 0x1e7, subw 0x0, time 14959742, (91,105), root:(2651,142),
    state 0x2000, keycode 133 (keysym 0xffeb, Super_L), same_screen YES,
    XLookupString gives 0 bytes:
    XmbLookupString gives 0 bytes:
    XFilterEvent returns: False

KeyPress event, serial 41, synthetic NO, window 0x9400001,
    root 0x1e7, subw 0x0, time 14960542, (91,105), root:(2651,142),
    state 0x2040, keycode 49 (keysym 0x6a3, Cyrillic_io), same_screen YES,
    XLookupString gives 2 bytes: (d1 91) "ё"
    XmbLookupString gives 2 bytes: (d1 91) "ё"
    XFilterEvent returns: False

KeyRelease event, serial 41, synthetic NO, window 0x9400001,
    root 0x1e7, subw 0x0, time 14960654, (91,105), root:(2651,142),
    state 0x2040, keycode 49 (keysym 0x6a3, Cyrillic_io), same_screen YES,
    XLookupString gives 2 bytes: (d1 91) "ё"
    XFilterEvent returns: False

KeyRelease event, serial 41, synthetic NO, window 0x9400001,
    root 0x1e7, subw 0x0, time 14964150, (91,105), root:(2651,142),
    state 0x2040, keycode 133 (keysym 0xffeb, Super_L), same_screen YES,
    XLookupString gives 0 bytes:
    XFilterEvent returns: False
```

