#ifndef RESULT_HPP
#define RESULT_HPP
#include <type_traits>
#include <utility>
#include <variant>

// 成功なら値 T、失敗なら理由 E のどちらか一方を持つ戻り値の型。
// 失敗の理由を呼び出し側に伝えたいときに、std::optional の代わりに使う。
// (C++23 の std::expected に相当するが、このカーネルは C++20 でビルドしている)
//
//   Result<uint64_t, LoadError> load(...)
//   {
//       if (壊れている)
//           return LoadError::kNotElf; // 失敗
//       return entry;                  // 成功
//   }
//
//   const auto entry = load(...);
//   if (!entry)
//       entry.error() を見る
//   *entry を使う
//
// 失敗を見落とさないよう、戻り値を捨てると警告になる。
// 成功か確かめずに値を取り出すなどの間違いは、例外が使えないので #UD を起こして止める。
template <typename T, typename E>
class [[nodiscard]] Result
{
    static_assert(!std::is_same_v<T, E>, "T と E が同じ型だと、return した値が成功か失敗か区別できない");

  public:
    Result(T value) : data_(std::in_place_index<0>, std::move(value)) { }
    Result(E error) : data_(std::in_place_index<1>, std::move(error)) { }

    // if (!result) で失敗を判定できるようにする。
    explicit operator bool() const
    {
        return data_.index() == 0;
    }

    T &operator*()
    {
        return *checked(std::get_if<0>(&data_));
    }
    const T &operator*() const
    {
        return *checked(std::get_if<0>(&data_));
    }
    T *operator->()
    {
        return checked(std::get_if<0>(&data_));
    }
    const T *operator->() const
    {
        return checked(std::get_if<0>(&data_));
    }

    const E &error() const
    {
        return *checked(std::get_if<1>(&data_));
    }

  private:
    template <typename P>
    static P *checked(P *pointer)
    {
        if (pointer == nullptr)
        {
            __builtin_trap();
        }
        return pointer;
    }

    std::variant<T, E> data_;
};

// 成功したときに返す値が無い場合。成功は return {}; と書く。
template <typename E>
class [[nodiscard]] Result<void, E>
{
  public:
    Result() = default;
    Result(E error) : data_(std::in_place_index<1>, std::move(error)) { }

    explicit operator bool() const
    {
        return data_.index() == 0;
    }

    const E &error() const
    {
        const E *error = std::get_if<1>(&data_);
        if (error == nullptr)
        {
            __builtin_trap();
        }
        return *error;
    }

  private:
    std::variant<std::monostate, E> data_;
};

#endif // RESULT_HPP
