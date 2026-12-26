#include "MainWindow.h"  // Подключаем класс главного окна, которое запускает всю программу.

// В Windows используем WinMain, чтобы графическое приложение не открывало консоль.
#ifdef _WIN32
#include <windows.h>  // Подключаем типы Windows, нужные для точки входа WinMain.

/* Создает главное окно Windows-приложения и запускает цикл событий FLTK. */
int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int)
{
    MainWindow window;  // Создает главное окно программы.
    window.show();      // Делает окно видимым.
    return Fl::run();   // Передает управление циклу событий FLTK.
}
#else
/* Создает главное окно на системах, где не используется точка входа WinMain. */
int main()
{
    MainWindow window;  // Создает главное окно программы.
    window.show();      // Делает окно видимым.
    return Fl::run();   // Передает управление циклу событий FLTK.
}
#endif
