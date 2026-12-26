#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <FL/Fl.H>                  // Подключаем цикл событий FLTK, таймеры и сведения о нажатой клавише.
#include <FL/Fl_Window.H>           // Подключаем базовый класс, из которого создаем главное окно программы.
#include <FL/Fl_Tabs.H>             // Подключаем вкладки, чтобы переключаться между поиском и справкой.
#include <FL/Fl_Group.H>            // Подключаем группы, чтобы объединять виджеты каждой вкладки.
#include <FL/Fl_Input.H>            // Подключаем поля ввода текста и искомой подстроки.
#include <FL/Fl_Button.H>           // Подключаем кнопки запуска поиска и управления шагами.
#include <FL/Fl_Choice.H>           // Подключаем выпадающий список выбора языка генерации.
#include <FL/Fl_Slider.H>           // Подключаем ползунок, которым задается интервал авто.
#include <FL/Fl_Box.H>              // Подключаем простые надписи для темы, автора и состояния программы.
#include <FL/Fl_Multiline_Output.H> // Подключаем многострочные поля для справки и статистики.
#include <FL/Fl_Scroll.H>           // Подключаем прокрутку, чтобы длинная справка помещалась в окне.
#include <FL/Fl_Table_Row.H>        // Подключаем таблицу с выделением строк для шагов алгоритма.
#include <string>                   // Подключаем строки, чтобы хранить текст и образец поиска.
#include <utility>                  // Подключаем пары подписей и значений для итоговых строк.
#include <vector>                   // Подключаем динамические массивы для шагов и найденных позиций.
#include "BoyerMoore.h"             // Подключаем алгоритм Бойера-Мура и его структуры данных.

/* Рисует текст, образец и результат сравнения на текущем шаге алгоритма.
   Класс нужен, чтобы наглядно показать перемещение образца по тексту. */
class SearchCanvas : public Fl_Widget {
public:
    /* Создает область графической визуализации. */
    SearchCanvas(int x, int y, int w, int h, const SearchResult& result);
    /* Выбирает шаг без копирования всей истории. */
    void setCurrentStep(int stepIndex);
    /* Рисует текст, образец и текущее сравнение. */
    void draw() override;

private:
    const SearchResult& result_;  // Главное окно хранит результат дольше, чем идет показ.
    int stepIndex_ = -1;     // Хранит номер отображаемого шага.
};

/* Показывает все сравнения, сдвиги и причины сдвигов в виде таблицы.
   Класс сам рисует ячейки, поэтому оформление таблицы не зависит от темы FLTK. */
class StepsTable : public Fl_Table_Row {
public:
    /* Создает таблицу шагов. */
    StepsTable(int x, int y, int w, int h, const SearchResult& result);
    /* Загружает строки нового поиска. */
    void setSteps();
    /* Показывает итог поиска Бойера-Мура. */
    void setSummary(const std::string& pattern);
    /* Настраивает отдельную таблицу для итоговых значений. */
    void enableSummary();
    /* Выделяет строку текущего шага. */
    void setCurrentStep(int step);
    /* Пересчитывает ширину столбцов. */
    void resize(int x, int y, int w, int h) override;

private:
    const SearchResult& result_;  // Читаем общие данные без второй копии шагов.
    std::vector<std::pair<std::string, std::string>> summary_;  // Хранит подписи и значения итоговых строк отдельно от шагов.
    bool summaryMode_ = false;  // Показывает, что таблица содержит только итоговые значения.
    int reasonWidth_ = 0;  // Измеряем причины сдвигов один раз при загрузке истории.
    int currentStep_ = -1;           // Хранит номер подсвеченной строки.
    /* Рисует ячейку или заголовок. */
    void draw_cell(TableContext context, int row, int col, int x, int y, int w, int h) override;
};

/* Собирает весь интерфейс программы и управляет поиском, визуализацией,
   горячими клавишами, загрузкой файлов и автоматическим воспроизведением. */
class MainWindow : public Fl_Window {
public:
    /* Создает окно и элементы интерфейса. */
    MainWindow();
    /* Останавливает таймер и возвращает диспетчер FLTK. */
    ~MainWindow() override;
    /* Адаптирует расположение виджетов к окну. */
    void resize(int x, int y, int w, int h) override;

private:
    Fl_Box* projectTitle_ = nullptr;       // Показывает тему курсового проекта.
    Fl_Box* studentInfo_ = nullptr;        // Показывает ФИО и группу.
    Fl_Tabs* tabs_ = nullptr;              // Переключает вкладки поиска и справки.
    Fl_Group* demo_ = nullptr;             // Содержит виджеты поиска.
    Fl_Group* help_ = nullptr;             // Содержит виджеты справки.
    Fl_Scroll* helpScroll_ = nullptr;      // Прокручивает справку по вертикали.
    Fl_Multiline_Output* helpText_ = nullptr;  // Показывает текст справки.
    Fl_Window* theoryWindow_ = nullptr;    // Хранит отдельное окно с теорией алгоритма.
    Fl_Scroll* theoryScroll_ = nullptr;    // Прокручивает длинный текст теории.
    Fl_Multiline_Output* theoryText_ = nullptr;  // Показывает теоретический материал.
    Fl_Input* textInput_ = nullptr;        // Принимает текст для поиска.
    Fl_Input* patternInput_ = nullptr;     // Принимает искомую подстроку.
    Fl_Button* runButton_ = nullptr;       // Запускает поиск.
    Fl_Button* randomButton_ = nullptr;    // Генерирует случайный текст.
    Fl_Button* loadButton_ = nullptr;      // Открывает TXT-файл.
    Fl_Button* theoryButton_ = nullptr;    // Открывает независимое окно теории.
    Fl_Button* testsButton_ = nullptr;     // Открывает тест по алгоритму.
    class Fl_Menu_Button* examplesMenu_ = nullptr;  // Дает выбрать готовые данные для поиска.
    Fl_Box* exampleHint_ = nullptr;        // Оставляем объяснение над итогами при просмотре шагов.
    Fl_Choice* languageChoice_ = nullptr;  // Хранит язык словаря.
    Fl_Box* languageLabel_ = nullptr;      // Подписывает список языка.
    Fl_Button* firstButton_ = nullptr;     // Возвращает к первому шагу.
    Fl_Button* previousButton_ = nullptr;  // Показывает предыдущий шаг.
    Fl_Button* nextButton_ = nullptr;      // Показывает следующий шаг.
    Fl_Button* playButton_ = nullptr;      // Запускает или останавливает авто.
    Fl_Slider* speedSlider_ = nullptr;     // Хранит задержку между шагами.
    Fl_Box* speedLabel_ = nullptr;         // Подписывает ползунок задержки.
    Fl_Box* statusBox_ = nullptr;          // Показывает сообщения программы.
    StepsTable* stepsTable_ = nullptr;     // Показывает шаги Бойера-Мура.
    StepsTable* summaryTable_ = nullptr;   // Отдельно показывает итог завершенного поиска.
    Fl_Box* summaryTitle_ = nullptr;       // Подписывает таблицу итогов.
    SearchCanvas* canvas_ = nullptr;       // Рисует текущее выравнивание образца.
    Fl_Box* tableTitle_ = nullptr;         // Подписывает таблицу истории выполнения.
    Fl_Box* tableHint_ = nullptr;          // Объясняет назначение столбцов истории.
    BoyerMoore algorithm_;                  // Выполняет поиск Бойера-Мура.
    SearchResult result_;                   // Хранит результат Бойера-Мура.
    int stepIndex_ = 0;                     // Хранит номер отображаемого шага.
    bool playing_ = false;                  // Показывает, работает ли таймер авто.

    /* Проверяет ввод и строит новый результат поиска. */
    void runSearch(bool example = false);  // Учебные примеры показывают и случаи с пустыми строками.
    /* Обновляет графику, таблицу и статистику. */
    void updateView();
    /* Переходит к следующему шагу. */
    void nextStep(bool fromPlayback = false);
    /* Переходит к предыдущему шагу. */
    void previousStep();
    /* Возвращает визуализацию к началу. */
    void firstStep();
    /* Запускает таймер автоматического показа. */
    void startPlayback();
    /* Удаляет таймер и возвращает подпись «Авто». */
    void stopPlayback();
    /* Переключает авто для кнопки и Ctrl+6. */
    void togglePlayback();
    /* Генерирует текст из встроенного словаря. */
    void generateRandom();
    /* Загружает проверенный UTF-8 TXT-файл. */
    void loadTextFile();
    /* Открывает справку и прокручивает ее вверх. */
    void showHelp();
    /* Открывает независимое окно с теорией алгоритма. */
    void showTheory();
    /* Открывает тест с разбором ошибок. */
    void runTests();

    /* Обрабатывает кнопку «Найти». */
    static void runCallback(Fl_Widget*, void*);
    /* Обрабатывает кнопку «Генерация». */
    static void randomCallback(Fl_Widget*, void*);
    /* Обрабатывает кнопку открытия файла. */
    static void loadCallback(Fl_Widget*, void*);
    /* Обрабатывает кнопку открытия теории. */
    static void theoryCallback(Fl_Widget*, void*);
    /* Обрабатывает кнопку запуска тестов. */
    static void testsCallback(Fl_Widget*, void*);
    /* Останавливает авто при изменении ввода. */
    static void inputChangedCallback(Fl_Widget*, void*);
    /* Обрабатывает кнопку начала. */
    static void firstCallback(Fl_Widget*, void*);
    /* Обрабатывает кнопку предыдущего шага. */
    static void previousCallback(Fl_Widget*, void*);
    /* Обрабатывает кнопку следующего шага. */
    static void nextCallback(Fl_Widget*, void*);
    /* Обрабатывает кнопку «Авто / Стоп». */
    static void playCallback(Fl_Widget*, void*);
    /* Выполняет очередной автоматический шаг. */
    static void timerCallback(void*);
    /* Перехватывает горячие клавиши до виджетов. */
    static int eventDispatch(int event, Fl_Window* window);
    /* Выполняет действие назначенной горячей клавиши. */
    int handleHotkey(int event);

    static MainWindow* activeWindow_;  // Хранит окно с активными горячими клавишами.
    static Fl_Event_Dispatch previousEventDispatch_;  // Хранит прежний диспетчер FLTK.
};

#endif // MAINWINDOW_H
