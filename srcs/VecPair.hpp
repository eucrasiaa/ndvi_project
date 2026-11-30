#pragma once
#include <array> 
#include <format>
#include <vector>
struct VecPair {
  std::array<double, 5> first;
  std::array<double, 5> second;
  // int& operator[](int row, int col) 
};
struct DynVecPair {
  std::vector<double> first;
  std::vector<double> second;
};

// template<>
// template <typename T>
// requires std::same_as<std::remove_cvref_t<T>, VecPair> ||
//                       std::same_as<std::remove_cvref_t<T>, DynVecPair>;
  
// template<>
template <typename coordPair>
requires std::same_as<coordPair, VecPair> || std::same_as<coordPair, DynVecPair>
struct std::formatter<coordPair, char> {
  enum class Field { Both, EastingOnly, NorthingOnly };
  Field field = Field::Both;
  bool multiline = false;
  bool showIdx = false;
  bool showLabels = false;
  int precis = -1; // default = -1 
  // m	Multiline mode
  // i "Point N"
  // l	labels Easting = ... m, Northing = ... m, def=rawnums
  // e or 0 or f	only Easting (first)
  // n or 1 or s	only Northing (second)
  // .N	decimal precision (e.g., .2 for {:.2f}, defaults to .6 or full)
  // constexpr auto parse(std::format_parse_context& ctx) {
  //   auto it = ctx.begin();
  //   if (it == ctx.end())
  //     return it;
  //   if (*it == '0' || *it == 'f' || *it == 'e'){  // 0, first, easting
  //     parseFormat = howToPrint::ONLY_FIRST;
  //     ++it;
  //   }
  //   else if (*it == '1' || *it == 's' || *it == 'n'){ //1, second, northing
  //     parseFormat = howToPrint::ONLY_SECOND;
  //     ++it;
  //   }
  //
  //   if (it != ctx.end() && *it != '}')
  //     throw std::format_error("Invalid format args for VecPair.");
  //   return it;
  // }
  constexpr auto parse(std::format_parse_context& ctx) {
    auto it = ctx.begin();
    const auto end = ctx.end();

    while (it != end && *it != '}') {
      switch (*it) {
        case '0': case 'f': case 'e':
          field = Field::EastingOnly; ++it;
          break;
        case '1': case 's': case 'n':
          field = Field::NorthingOnly; ++it;
          break;
        case 'm':
          multiline = true; ++it;
          break;
        case 'i':
          showIdx = true; ++it;
          break;
        case 'l':
          showLabels = true; ++it;
          break;
        case '.': {
          ++it;
          if (it == end || *it < '0' || *it > '9') {
            throw std::format_error("Expected precision digits after '.'");
          }
          precis = 0;
          while (it != end && *it >= '0' && *it <= '9') {
            precis = precis * 10 + (*it - '0');
            ++it;
          }
          break;
        }
        default:
          throw std::format_error("Invalid!!! bad format specifier for CoordPair");
      }
    }
    return it;
  }
  template <class FmtContext>
    auto format(const coordPair& pair, FmtContext& ctx) const {
      auto out = ctx.out();
      auto fmtNum = [&](double val) {
        if (precis >= 0) {
          return std::format_to(out, "{:.{}f}", val, precis);
        }
        return std::format_to(out, "{}", val);
      };
      //default arrprint mode
      if (!multiline) {
        auto writeSeqLmbda = [&](const auto& seq) {
          *out++ = '[';
          for (size_t i = 0; i < seq.size(); ++i) {
            if (i > 0) out = std::format_to(out, ", ");
            out = fmtNum(seq[i]);
          }
          *out++ = ']';
        };
        if (field == Field::EastingOnly) {
          writeSeqLmbda(pair.first);
        } else if (field == Field::NorthingOnly) {
          writeSeqLmbda(pair.second);
        } else {
          *out++ = '(';
          writeSeqLmbda(pair.first);
          out = std::format_to(out, ", ");
          writeSeqLmbda(pair.second);
          *out++ = ')';
        }
        return out;
      }
      //multiline pretty mode
      const size_t count = std::min(pair.first.size(), pair.second.size());
      for (size_t i = 0; i < count; ++i) {
        if (i > 0) *out++ = '\n';
        if (showIdx) {
          out = std::format_to(out, "Point {}: ", i);
        }
        if (field != Field::NorthingOnly) {
          if (showLabels) out = std::format_to(out, "Easting = ");
          out = fmtNum(pair.first[i]);
          if (showLabels) out = std::format_to(out, " m");
        }
        if (field == Field::Both) {
          out = std::format_to(out, ", ");
        }
        if (field != Field::EastingOnly) {
          if (showLabels) out = std::format_to(out, "Northing = ");
          out = fmtNum(pair.second[i]);
          if (showLabels) out = std::format_to(out, " m");
        }
      }
      return out;
    }

  // template<class FmtContext>
  //   auto format(const VecPair& pair, FmtContext& ctx) const {
  //     switch (parseFormat) {
  //       case howToPrint::ONLY_FIRST:
  //         return std::format_to(ctx.out(), "{}", pair.first);
  //       case howToPrint::ONLY_SECOND:
  //         return std::format_to(ctx.out(), "{}", pair.second);
  //       case howToPrint::BOTH:
  //       default:
  //         return std::format_to(ctx.out(), "({}, {})", pair.first, pair.second);
  //     }
  //   }

};
