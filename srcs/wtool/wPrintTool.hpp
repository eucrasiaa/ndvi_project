#ifndef W_PRINT_TOOL_H
#define W_PRINT_TOOL_H

// #pragma once
// #define ANSI_USE_CONST_CHAR
// #define ANSI_NO_FUNCTS
// #define ANSI_NO_COLOR_FUNCTS

#include <cstdio>

#if ((defined(_MSVC_LANG) && _MSVC_LANG >= 201703L) || (__cplusplus >= 201703L)) && !defined(ANSI_USE_CONST_CHAR)
// #if (__cplusplus >= 201703L) &&  !defined(ANSI_USE_CONST_CHAR)
  #define ANSI_IS_CXX17 1
  #include <string_view>
  #include <charconv>
  #include <type_traits>
  #include <utility>
  #define ANSI_STR_TYPE constexpr std::string_view
  #if defined(__has_include) && __has_include(<format>)
    #include <format>
    #include <string>
  #endif
#else
  #define ANSI_STR_TYPE constexpr const char*
  #include <iostream>
  //#error "C++11 or up needed.. sorry"
#endif



namespace term {
    namespace mv { 
        ANSI_STR_TYPE CLEAR_ALL       = "\033[2J";
        ANSI_STR_TYPE CLEAR_LINE      = "\033[2K";
        ANSI_STR_TYPE CLEAR_TO_EOL    = "\033[0K";
        ANSI_STR_TYPE CURSOR_HOME     = "\033[H";
        ANSI_STR_TYPE CURSOR_HIDE     = "\033[?25l";
        ANSI_STR_TYPE CURSOR_SHOW     = "\033[?25h";
        ANSI_STR_TYPE CURSOR_LINEHOME = "\033[1G"; 
    }

    namespace format {
        ANSI_STR_TYPE RESET         = "\033[0m";
        ANSI_STR_TYPE BOLD          = "\033[1m";
        ANSI_STR_TYPE DIM           = "\033[2m";
        ANSI_STR_TYPE ITALIC        = "\033[3m";
        ANSI_STR_TYPE UNDERLINE     = "\033[4m";
        ANSI_STR_TYPE BLINK         = "\033[5m";
        ANSI_STR_TYPE REVERSE       = "\033[7m";
        ANSI_STR_TYPE STRIKETHROUGH = "\033[9m";
    }

    namespace fg {
        ANSI_STR_TYPE BLACK   = "\033[30m";
        ANSI_STR_TYPE RED     = "\033[31m";
        ANSI_STR_TYPE GREEN   = "\033[32m";
        ANSI_STR_TYPE YELLOW  = "\033[33m";
        ANSI_STR_TYPE BLUE    = "\033[34m";
        ANSI_STR_TYPE MAGENTA = "\033[35m";
        ANSI_STR_TYPE CYAN    = "\033[36m";
        ANSI_STR_TYPE WHITE   = "\033[37m";

        ANSI_STR_TYPE B_BLACK   = "\033[90m";
        ANSI_STR_TYPE B_RED     = "\033[91m";
        ANSI_STR_TYPE B_GREEN   = "\033[92m";
        ANSI_STR_TYPE B_YELLOW  = "\033[93m";
        ANSI_STR_TYPE B_BLUE    = "\033[94m";
        ANSI_STR_TYPE B_MAGENTA = "\033[95m";
        ANSI_STR_TYPE B_CYAN    = "\033[96m";
        ANSI_STR_TYPE B_WHITE   = "\033[97m";
    }

    namespace bg {
        ANSI_STR_TYPE BLACK   = "\033[40m";
        ANSI_STR_TYPE RED     = "\033[41m";
        ANSI_STR_TYPE GREEN   = "\033[42m";
        ANSI_STR_TYPE YELLOW  = "\033[43m";
        ANSI_STR_TYPE BLUE    = "\033[44m";
        ANSI_STR_TYPE MAGENTA = "\033[45m";
        ANSI_STR_TYPE CYAN    = "\033[46m";
        ANSI_STR_TYPE WHITE   = "\033[47m";
    }
#ifndef ANSI_NO_UNICODE_BLOCKS

    namespace block {
        ANSI_STR_TYPE FULL   = "\u2588";
        ANSI_STR_TYPE DSHADE = "\u2593";
        ANSI_STR_TYPE MSHADE = "\u2592";
        ANSI_STR_TYPE LSHADE = "\u2591";
    }

#endif
// #if defined(ANSI_IS_CXX17) && !defined(ANSI_USE_CONST_CHAR)
#if ((defined(_MSVC_LANG) && _MSVC_LANG >= 201703L) || (__cplusplus >= 201703L)) && !defined(ANSI_USE_CONST_CHAR)

#if defined(__cpp_lib_format)
    template <typename... Args>
    inline void print_fmt(std::format_string<Args...> fmt, Args&&... args) {
        const std::string rendered = std::format(fmt, std::forward<Args>(args)...);
        std::fwrite(rendered.data(), sizeof(char), rendered.size(), stdout);
    }

    template <typename... Args>
    inline void println(std::format_string<Args...> fmt, Args&&... args) {
        print_fmt(fmt, std::forward<Args>(args)...);
        std::fputc('\n', stdout);
    }

    template <typename... Args>
      inline void println_color(std::string_view color, std::format_string<Args...> fmt, Args&&... args) {
        std::fwrite(color.data(), sizeof(char), color.size(), stdout);
        print_fmt(fmt, std::forward<Args>(args)...);
        std::fwrite(format::RESET.data(), sizeof(char), format::RESET.size(), stdout);
        std::fputc('\n', stdout);
      }
#endif

    inline void print(std::string_view sv) {
        std::fwrite(sv.data(), sizeof(char), sv.size(), stdout);
    }

    inline void print(char c) {std::fputc(c, stdout);}
    inline void print(bool b) {print(b ? std::string_view{"true"} : std::string_view{"false"});}
    //BLEH!
    template <typename T>
    inline void print(T val) {
      if constexpr (std::is_integral_v<T>) {
        char buf[24];
        if (auto [ptr, ec] = std::to_chars(buf, buf + sizeof(buf), val); ec == std::errc{}) {
          std::fwrite(buf, sizeof(char), ptr - buf, stdout);
        }
      } else {
        static_assert(std::is_integral_v<T>, "Unsupported type passed to term::print");
      }
    }
    //#foldexpressionFTW
    // hte first second helps prevent overloads to this when better handled above
    template <typename First, typename Second, typename... Rest>
    inline void print(First&& first, Second&& second, Rest&&... rest) {
        print(std::forward<First>(first));
        print(std::forward<Second>(second));
        (print(std::forward<Rest>(rest)), ...);
    }
    // template <typename... Args>
    // inline void print(Args&&... args) {
    //     (print(std::forward<Args>(args)), ...);
    // }
#else // c++11 fallback
    template <typename T>
    inline void print(T&& val) {
        std::cout << std::forward<T>(val); 
    }
    inline void print(const char* str) {
        std::fputs(str, stdout);
    }
    inline void print() {}
    template <typename T, typename... Args>
    inline void print(T&& first, Args&&... args) {
        print(std::forward<T>(first));
        print(std::forward<Args>(args)...);
    }
#endif

    // #ifndef ANSI_USE_CONST_CHAR
    //
    // inline void print() {}
    // inline void print(std::string_view sv) {
    //     std::fwrite(sv.data(), sizeof(char), sv.size(), stdout);
    // }
    //
    // template <typename T, typename... Args>
    // inline void print(T&& first, Args&&... args) {
    //   print(std::forward<T>(first));
    //   print(std::forward<Args>(args)...);
    // }
    // #else
    // inline void print(const char* str) {
    //     std::fputs(str, stdout);
    // }
    // #endif
    inline void reset(){ print(format::RESET); };


    template <typename T>
    inline void printRep(T&& block, size_t count) {
      for (size_t i = 0; i < count; ++i) {
        print(block);
      }
    }
#ifndef ANSI_NO_FUNCTS
    inline void clear_all()   { print(mv::CLEAR_ALL); }
    inline void clear_line()  { print(mv::CLEAR_LINE); }
    inline void cursor_home() { print(mv::CURSOR_HOME); }
    inline void move_to(int row, int col) {
        std::fprintf(stdout, "\033[%d;%dH", row, col);
    }
    inline void move_up(int rows, bool clear = false) {
        if (clear) {
            std::fprintf(stdout, "\033[%dA\033[2K", rows);
        } else {
            std::fprintf(stdout, "\033[%dA", rows);
        }
    }
    inline void move_down(int rows, bool clear = false) {
        if (clear) {
            std::fprintf(stdout, "\033[%dB\033[2K", rows);
        } else {
            std::fprintf(stdout, "\033[%dB", rows);
        }
    }
#endif 

#ifndef ANSI_NO_COLOR_FUNCTS
    inline void set_fg_8bit(int color_id) {
        std::fprintf(stdout, "\033[38;5;%dm", color_id);
    }

    inline void set_bg_8bit(int color_id) {
        std::fprintf(stdout, "\033[48;5;%dm", color_id);
    }

    inline void set_fg_rgb(int r, int g, int b) {
        std::fprintf(stdout, "\033[38;2;%d;%d;%dm", r, g, b);
    }

    inline void set_bg_rgb(int r, int g, int b) {
        std::fprintf(stdout, "\033[48;2;%d;%d;%dm", r, g, b);
    }
#endif
}



#undef ANSI_STR_TYPE
#endif // W_PRINT_TOOL_H
