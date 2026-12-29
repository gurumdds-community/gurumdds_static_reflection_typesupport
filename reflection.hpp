#pragma once

#include <meta>

#include <algorithm>
#include <array>
#include <charconv>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

#include <gurumdds/dds.h>

/*
###미구현###
1.재귀 타입
2.스키마 진화
*/

namespace dds::static_reflection {
struct idl_t{};
inline constexpr idl_t idl{};

/*
struct [[= dds::static_reflection::idl, = dds::static_reflection::final, = dds::static_reflection::nested]] Point {
    int x;
};

struct [[= dds::static_reflection::idl, = dds::static_reflection::modifiable]] Sample {
    [[= dds::static_reflection::id{10}, = dds::static_reflection::key]] int device;
    [[= dds::static_reflection::id{20}]] Point points[2];
    [[= dds::static_reflection::id{21}]] int value;
};
*/
struct key_t {};
inline constexpr key_t key{};

struct id {
    std::uint32_t value;
};

struct optional_t {};
inline constexpr optional_t optional{};

struct external_t {};
inline constexpr external_t external{};

struct bound{
	std::uint32_t value;
};

//union이 겹치므로 variant로 작명
struct variant_t {};
inline constexpr variant_t variant{};

//case가 겹치므로 when으로 작명
template <typename D>
struct when{
	D value;
};

//default가 겹치므로 fallback으로 작명
struct fallback_t {};
inline constexpr fallback_t fallback{};

//상속용
struct base_t{};
inline constexpr base_t base{};

// mutable은 예약어라 못씀. modifiable로 작명함.
enum class extensibility { final, appendable, modifiable };
inline constexpr extensibility final{extensibility::final};
inline constexpr extensibility appendable{extensibility::appendable};
inline constexpr extensibility modifiable{extensibility::modifiable};

enum class type_kind { nested };
inline constexpr type_kind nested{type_kind::nested};
} // namespace dds::static_reflection

namespace dds::static_reflection::detail {
template <typename T>
concept is_idl =
    std::is_class_v<T> && std::is_aggregate_v<T> && std::is_standard_layout_v<T> &&
    std::is_trivially_copyable_v<T> &&
    (std::meta::annotations_of_with_type(^^T, ^^idl_t).size() == 1);
} // namespace dds::static_reflection::detail

namespace dds::static_reflection::detail::utils {
template <typename T>
consteval auto get_typename() {
	return std::meta::display_string_of(^^T);
}

template <typename T, std::size_t I>
consteval std::meta::info member_at() {
	return std::meta::nonstatic_data_members_of(^^T, std::meta::access_context::current())[I];
}

template <typename Integer>
consteval std::string decimal_to_string(Integer value) {
	char digits[32]{};
	const auto result{std::to_chars(digits, digits + sizeof(digits), value)};

	return std::string(digits, result.ptr);
}

template <std::size_t N>
struct fixed_string {
	char chars[N]{};

	constexpr fixed_string(const char (&text)[N]) {
		std::copy_n(text, N, chars);
	}

	constexpr std::string_view view() const {
		return {chars, N - 1};
	}
};
} // namespace dds::static_reflection::detail::utils

namespace dds::static_reflection::detail::primitive {
template <typename T>
consteval char get_typecode() {
	if constexpr (std::same_as<T, bool>)
		return 'z';
	else if constexpr (std::same_as<T, dds_Char>)
		return 'c';
	else if constexpr (std::same_as<T, dds_Float>)
		return 'f';
	else if constexpr (std::same_as<T, dds_Double>)
		return 'd';
	else if constexpr (std::unsigned_integral<T> && sizeof(T) == 1)
		return 'B'; // octet
	else if constexpr (std::signed_integral<T> && sizeof(T) == 2)
		return 's';
	else if constexpr (std::unsigned_integral<T> && sizeof(T) == 2)
		return 'S';
	else if constexpr (std::signed_integral<T> && sizeof(T) == 4)
		return 'i';
	else if constexpr (std::unsigned_integral<T> && sizeof(T) == 4)
		return 'I';
	else if constexpr (std::signed_integral<T> && sizeof(T) == 8)
		return 'l';
	else if constexpr (std::unsigned_integral<T> && sizeof(T) == 8)
		return 'L';
	else if constexpr (std::same_as<T, dds_String>)
    	return '\'';
	else
		static_assert(sizeof(T) == 0, "unsupported primitive type");
}
} // namespace dds::static_reflection::detail::primitive

namespace dds::static_reflection::detail::enumerator {
template <typename E>
inline constexpr unsigned int enum_bit_bound{0};

template <typename E, std::meta::info Literal>
consteval std::string enum_literal_to_string() {
	constexpr auto value{std::to_underlying(std::meta::extract<E>(Literal))};
	static_assert(std::in_range<dds_Long>(value), "DDS enum literal must fit in dds_Long");

	std::string row{"z(name="};
	row += std::meta::identifier_of(Literal);
	row += ",value=";
	row += utils::decimal_to_string(static_cast<std::uint64_t>(value));
	row += ')';

	return row;
}

template <typename E, std::size_t... I>
consteval auto build_enum_metadata(std::index_sequence<I...>) {
	constexpr auto literals{std::define_static_array(std::meta::enumerators_of(^^E))};

	std::string header{"!ae(type="};
	header += utils::get_typename<E>();
	header += ",member=";
	header += utils::decimal_to_string(sizeof...(I));
	header += ",bit_bound=";
	header += utils::decimal_to_string(enum_bit_bound<E>);
	header += ')';

	return std::array<const char*, sizeof...(I) + 1>{
		std::define_static_string(header),
		std::define_static_string(enum_literal_to_string<E, literals[I]>())...
	};
}

template <typename E>
concept is_enumerator = std::is_enum_v<E> &&
	sizeof(E) == sizeof(dds_Long) &&
	alignof(E) == alignof(dds_Long) &&
	(enum_bit_bound<E> == 0 || enum_bit_bound<E> == 32);

template <is_enumerator E>
consteval auto enum_metadata() {
	constexpr auto count{std::meta::enumerators_of(^^E).size()};
	static_assert(count > 0, "DDS enum must have at least one literal");

	return build_enum_metadata<E>(std::make_index_sequence<count>{});
}

template <is_enumerator E>
dds_TypeSupport* enum_type_support() {
	static auto* support{[]() -> dds_TypeSupport* {
		static auto metadata{enum_metadata<E>()};
		auto* ts{dds_TypeSupport_early_create2(metadata.data(), metadata.size())};

		if (ts && dds_TypeSupport_early_initialize(ts) != dds_RETCODE_OK) {
			dds_TypeSupport_delete(ts);
			return nullptr;
		}

		return ts;
	}()};

	return support;
}
} // namespace dds::static_reflection::detail::enumerator

namespace dds::static_reflection::detail::sequence {
template <typename T>
struct native;

template <is_idl T>
struct native<T> {
	using type = dds_DataSeq;
};

template <enumerator::is_enumerator T>
struct native<T> {
	using type = dds_LongSeq;
};

template <>
struct native<bool> {
	using type = dds_BooleanSeq;
};

#define REFLECTION_SEQUENCE_NATIVE(T) \
	template <> struct native<T> { using type = T##Seq; };

REFLECTION_SEQUENCE_NATIVE(dds_Char)
REFLECTION_SEQUENCE_NATIVE(dds_Octet)
REFLECTION_SEQUENCE_NATIVE(dds_Short)
REFLECTION_SEQUENCE_NATIVE(dds_UnsignedShort)
REFLECTION_SEQUENCE_NATIVE(dds_Long)
REFLECTION_SEQUENCE_NATIVE(dds_UnsignedLong)
REFLECTION_SEQUENCE_NATIVE(dds_LongLong)
REFLECTION_SEQUENCE_NATIVE(dds_UnsignedLongLong)
REFLECTION_SEQUENCE_NATIVE(dds_Float)
REFLECTION_SEQUENCE_NATIVE(dds_Double)
REFLECTION_SEQUENCE_NATIVE(dds_String)
#undef REFLECTION_SEQUENCE_NATIVE
} // namespace dds::static_reflection::detail::sequence

namespace dds::static_reflection {
template <typename T>
struct sequence {
	using element_type = std::remove_cv_t<T>;
	using native_type = typename detail::sequence::native<element_type>::type;

	native_type* native{};
};
} // namespace dds::static_reflection

namespace dds::static_reflection::detail::sequence {
template <typename T>
inline constexpr bool is_sequence_v{false};

template <typename T>
inline constexpr bool is_sequence_v<::dds::static_reflection::sequence<T>>{true};

template <typename T>
concept is_sequence = is_sequence_v<std::remove_cv_t<T>>;

template <typename T>
consteval auto element_or_self() {
	if constexpr (is_sequence<T>) {
		return std::type_identity<typename T::element_type>{};
	} else {
		return std::type_identity<T>{};
	}
}
} // namespace dds::static_reflection::detail::sequence

namespace dds::static_reflection::detail::annotation {
template <std::meta::info Entity, typename A>
consteval std::optional<A> annotation_value() {
	constexpr auto count{std::meta::annotations_of_with_type(Entity, ^^A).size()};

	static_assert(count <= 1, "duplicate DDS annotation");

	if constexpr (count == 1) {
		return std::meta::extract<A>(std::meta::annotations_of_with_type(Entity, ^^A).front());
	} else {
		return std::nullopt;
	}
}

template <std::meta::info Member>
concept is_optional = annotation_value<Member, ::dds::static_reflection::optional_t>().has_value();

template <std::meta::info Member>
concept is_external = annotation_value<Member, ::dds::static_reflection::external_t>().has_value();

template <std::meta::info Member>
concept indirect = is_optional<Member> || is_external<Member>;

template <typename T>
concept is_variant = annotation_value<^^T, ::dds::static_reflection::variant_t>().has_value();

template <std::meta::info Member>
using field_value_t = std::conditional_t<indirect<Member>,
    std::remove_pointer_t<typename [:std::meta::type_of(Member):]>,
    typename [:std::meta::type_of(Member):]>;

template <std::meta::info Member>
consteval std::string field_attributes() {
	constexpr auto id{annotation_value<Member, ::dds::static_reflection::id>()};
	constexpr bool key{annotation_value<Member, ::dds::static_reflection::key_t>().has_value()};
	constexpr auto bound{annotation_value<Member, ::dds::static_reflection::bound>()};

	static_assert(!indirect<Member> || std::is_pointer_v<typename [:std::meta::type_of(Member):]>,
        "dds::static_reflection::option requires a pointer field");
	static_assert(!(is_optional<Member> && key), "a DDS key cannot be optional");

	std::string attributes;

	if constexpr (bound.has_value()) {
		using field_type = field_value_t<Member>;
		static_assert(std::same_as<std::remove_cv_t<field_type>, dds_String> ||
		                  sequence::is_sequence<field_type>,
		              "dds::static_reflection::bound requires a string or sequence field");
		static_assert(bound->value > 0, "dds::static_reflection::bound must be positive");

		attributes += "maximum=";
		attributes += utils::decimal_to_string(bound->value);
		attributes += ',';
	}

	if constexpr (id.has_value()) {
		attributes += "id=";
		attributes += utils::decimal_to_string(id->value);
		attributes += ',';
	}

	if constexpr (key) {
		attributes += "key,";
	}

	if constexpr (is_optional<Member>) {
		attributes += "optional,";
	}

	if constexpr (is_external<Member>) {
		attributes += "external,";
	}

	attributes += "name=";
	attributes += std::meta::identifier_of(Member);

	return attributes;
}
} // namespace dds::static_reflection::detail::annotation

namespace dds::static_reflection {
template <detail::utils::fixed_string Alias, typename Original, std::uint32_t Max = 0>
struct type_def {
	using value_type = Original;
	static constexpr std::string_view alias{Alias.view()};
	static constexpr std::uint32_t maximum{Max};

	static_assert(Max == 0 ||
		std::same_as<Original, dds_String> ||
		detail::sequence::is_sequence<Original>,
		"a typedef bound requires a string or sequence");

	constexpr type_def& operator=(const Original& input)
		noexcept(std::is_nothrow_assignable_v<Original&, const Original&>)
		requires std::is_assignable_v<Original&, const Original&>{
		value = input;
		return *this;
	}

	constexpr type_def& operator=(const Original& input)
		requires (std::rank_v<Original> == 1 &&
				std::is_copy_assignable_v<std::remove_extent_t<Original>>)
	{
		for (std::size_t i{0}; i < std::extent_v<Original>; ++i) {
			value[i] = input[i];
		}
		return *this;
	}

	constexpr type_def& operator=(const Original& input)
    requires (std::rank_v<Original> == 2 &&
              std::is_copy_assignable_v<std::remove_all_extents_t<Original>>){
		for (std::size_t row{0}; row < std::extent_v<Original, 0>; ++row) {
			for (std::size_t col{0}; col < std::extent_v<Original, 1>; ++col) {
				value[row][col] = input[row][col];
			}
		}
		return *this;
	}

	constexpr decltype(auto) operator[](std::size_t index) noexcept
		requires std::is_bounded_array_v<Original>{
		return value[index];
	}

	constexpr decltype(auto) operator[](std::size_t index) const noexcept
		requires std::is_bounded_array_v<Original>{
		return value[index];
	}

	Original value;
};

#define TYPEDEF(alias, ...) \
	using alias = ::dds::static_reflection::type_def<#alias, __VA_ARGS__>;

namespace detail::type_def {
template <typename T>
inline constexpr bool is_type_def{false};

template <::dds::static_reflection::detail::utils::fixed_string Alias, typename Original, std::uint32_t Max>
inline constexpr bool is_type_def<::dds::static_reflection::type_def<Alias, Original, Max>>{true};
} // namespace detail::type_def

namespace detail {
template <typename T>
concept supported_type = is_idl<T> || type_def::is_type_def<T>;
} // namespace detail

template <detail::supported_type T>
class type_support;

template <typename T>
struct writer {
public:
	dds_ReturnCode_t operator()(
	    const T* data, dds_InstanceHandle_t handle = dds_HANDLE_NIL, const dds_Time_t* timestamp = nullptr) const {
		if (timestamp == nullptr) {
			return dds_DataWriter_write(self, (const void*)data, handle);
		} else {
			return dds_DataWriter_write_w_timestamp(self, (const void*)data, handle, timestamp);
		}
	}

private:
	explicit writer(dds_DataWriter* native_writer)
	    : self(native_writer) {
	}

	dds_DataWriter* self;

	friend class type_support<T>;
};

template <detail::supported_type T>
class type_support {
public:
	dds_TypeSupport* handle() const {
		return handle_impl<true>();
	}

	writer<T> make_writer(dds_DataWriter* native_writer) const {
		return writer<T>{native_writer};
	}

private:
	template <detail::supported_type U>
	friend class type_support;

	template <bool Topic>
	static dds_TypeSupport* handle_impl() {
		static auto* support{[]() -> dds_TypeSupport* {
			static auto metadata{make_metadata<Topic>()};
			auto* ts{dds_TypeSupport_early_create2(metadata.data(), metadata.size())};
			if (!ts) {
				return nullptr;
			}

			if (!refer_fields(ts, std::make_index_sequence<member_count()>{}) ||
			    dds_TypeSupport_early_initialize(ts) != dds_RETCODE_OK) {
				dds_TypeSupport_delete(ts);
				return nullptr;
			}

			return ts;
		}()};

		return support;
	}

	template <bool Topic>
	static consteval std::string header() {
		if constexpr (detail::type_def::is_type_def<T>) {
			std::string row{"!aa(type="};
			row += T::alias;
			row += ",member=1)";

			return row;
		}

		std::string row{};
		if (detail::annotation::is_variant<T>){
			row += "!au(type=";
		}else{
			row += "!a{(type=";
		}

		row += detail::utils::get_typename<T>();
		row += ",member=";
		row += detail::utils::decimal_to_string(member_count());

		if constexpr (has_base()) {
			using base = typename decltype(base_type())::type;
			row += ",inherit=";
			row += detail::utils::get_typename<base>();
		}

		if constexpr (detail::annotation::is_variant<T>){
			using disc = typename decltype(discriminator_type())::type;
			row += ",discriminator_type";

			if constexpr (!std::is_enum_v<disc>){
				row += '=';
				row += detail::primitive::get_typecode<disc>();
			}
		}

		constexpr auto kind{detail::annotation::annotation_value<^^T, ::dds::static_reflection::type_kind>()};
		constexpr auto ext{detail::annotation::annotation_value<^^T, ::dds::static_reflection::extensibility>()};

		if constexpr (Topic && kind != ::dds::static_reflection::nested) {
			row += ",topic";
		}

		if constexpr (ext == ::dds::static_reflection::final) {
			row += ",final";
		} else if constexpr (ext == ::dds::static_reflection::appendable) {
			row += ",appendable";
		} else if constexpr (ext == ::dds::static_reflection::modifiable) {
			row += ",mutable";
		}

		if constexpr (kind == ::dds::static_reflection::nested) {
			row += ",nested";
		}

		row += ')';

		return row;
	}

	template <std::meta::info Member, typename D>
	static consteval void append_case_attributes(std::string& attributes){
		using label = ::dds::static_reflection::when<D>;

		constexpr auto count{std::meta::annotations_of_with_type(Member, ^^label).size()};
		constexpr bool fallback{detail::annotation::annotation_value<Member, ::dds::static_reflection::fallback_t>().has_value()};

		static_assert(count > 0 || fallback, "DDS union branch requires a case or default");

		for (auto it : std::meta::annotations_of_with_type(Member, ^^label)){
			const auto value{std::meta::extract<label>(it).value};
			attributes += ",discriminator_value=";

			if constexpr (std::is_enum_v<D>){
				attributes += detail::utils::decimal_to_string(std::to_underlying(value));
			} else {
				attributes += detail::utils::decimal_to_string(+value);
			}
		}

		if constexpr (fallback){
			attributes += ",discriminator_value=default";
		}
	}

	static consteval auto field_owner(){
		if constexpr (detail::annotation::is_variant<T>){
			static_assert(std::meta::nonstatic_data_members_of(^^T, std::meta::access_context::current()).size() == 2,
				"DDS union requires a discriminator and a payload");

			constexpr auto member{detail::utils::member_at<T, 1>()};
			using payload = [:std::meta::type_of(member):];
			static_assert(std::is_union_v<payload>, "DDS union payload must be a C++ union");

			return std::type_identity<payload>{};
		} else {
			return std::type_identity<T>{};
		}
	}

	template <std::size_t I>
	static consteval std::meta::info field_member(){
		using owner = typename decltype(field_owner())::type;

		return detail::utils::member_at<owner, I + has_base()>();
	}

	// 필드 개수를 상수식으로 변환
	// vector<info>를 정적 배열로 바꾸고 extent로 조회
	static consteval std::size_t member_count() {
		using owner = typename decltype(field_owner())::type;

		return std::meta::nonstatic_data_members_of(
		    ^^owner, std::meta::access_context::current()).size() - has_base();
	}

	static consteval auto discriminator_type(){
		constexpr auto member{detail::utils::member_at<T,0>()};
		using disc = [:std::meta::type_of(member):];

		static_assert(std::integral<disc> || detail::enumerator::is_enumerator<disc>,
			"unsupported DDS union discriminator");

		return std::type_identity<disc>{};
	}

	static consteval bool has_enum_discriminator(){
		if constexpr (detail::annotation::is_variant<T>){
			using disc = typename decltype(discriminator_type())::type;

			return std::is_enum_v<disc>;
		}

		return false;
	}

	static consteval bool has_base(){
		constexpr auto members{std::define_static_array(
			std::meta::nonstatic_data_members_of(^^T, std::meta::access_context::current()))};

		constexpr auto markcnt{[=] {
			std::size_t count{0};
			for (auto member : members){
				count += std::meta::annotations_of_with_type(member, ^^::dds::static_reflection::base_t).size();
			}

			return count;
		}()};

		constexpr bool isfirst{!members.empty() && !std::meta::annotations_of_with_type(members.front(), ^^::dds::static_reflection::base_t).empty()};

		static_assert(markcnt == static_cast<std::size_t>(isfirst),
			"dds::static_reflection::base can only appear once, on the first member");
		static_assert(!isfirst || !detail::annotation::is_variant<T>,
			"a DDS union cannot inherit a struct");

		return isfirst;
	}

	static consteval auto base_type(){
		constexpr auto member{detail::utils::member_at<T,0>()};
		using base = [:std::meta::type_of(member):];

		static_assert(detail::is_idl<base> && !detail::annotation::is_variant<base>,
				"dds::static_reflection::base requires an inline DDS struct");
		static_assert(!detail::annotation::indirect<member>,
				"dds::static_reflection::base cannot be optional or external");

		return std::type_identity<base>{};
	}

	template <typename U>
	static consteval std::string type_row(std::string_view attributes = {}) {
		using plain_type = std::remove_cv_t<U>;

		static_assert(!detail::sequence::is_sequence<plain_type>,
		              "nested sequences and arrays of sequences are not supported");

		std::string row;
		if constexpr (std::is_enum_v<plain_type> || detail::supported_type<plain_type>) {
			if constexpr (detail::type_def::is_type_def<plain_type>) {
				row = "a(type=";
				row += plain_type::alias;
			} else {
				if constexpr (std::is_enum_v<plain_type>) {
					row = "e(type=";
				} else if constexpr (detail::annotation::is_variant<plain_type>) {
					row = "u(type=";
				} else {
					row = "{(type=";
				}

				row += detail::utils::get_typename<plain_type>();
			}

			if (!attributes.empty()) {
				row += ',';
				row += attributes;
			}
		} else {
			row += detail::primitive::get_typecode<plain_type>();
			row += '(';
			row += attributes;
		}

		row += ')';

		return row;
	}

	template <typename Array, std::size_t... D>
	static consteval std::string array_row(std::string_view attributes, std::index_sequence<D...>) {
		std::string row{"[(dimension="};

		auto appendextent{[&](std::size_t extent, std::size_t index) {
			if (index != 0) {
				row += '*';
			}
			row += detail::utils::decimal_to_string(extent);
		}};
		(appendextent(std::extent_v<Array, D>, D), ...);

		if (!attributes.empty()) {
			row += ',';
			row += attributes;
		}

		row += ')';

		return row;
	}

	template <std::size_t I>
	static consteval auto field_at() {
		constexpr auto member{field_member<I>()};
		static_assert(std::meta::is_public(member));
		static_assert(!std::meta::is_bit_field(member));

		using field_type = detail::annotation::field_value_t<member>;
		std::string attributes{};

		if constexpr (detail::type_def::is_type_def<T>){
			if constexpr (T::maximum > 0){
				attributes = "maximum=";
				attributes += detail::utils::decimal_to_string(T::maximum);
			}
		} else {
			attributes = detail::annotation::field_attributes<member>();
		}

		if constexpr (detail::annotation::is_variant<T>){
			using disc = typename decltype(discriminator_type())::type;
			append_case_attributes<member, disc>(attributes);
		}

		if constexpr (detail::sequence::is_sequence<field_type>) {
			using element_type = typename std::remove_cv_t<field_type>::element_type;

			std::string row{"<("};
			row += attributes;
			row += ')';

			return std::array{
				std::define_static_string(row),
				std::define_static_string(type_row<element_type>())
			};
		} else if constexpr (std::is_bounded_array_v<field_type>) {
			using element_type = std::remove_all_extents_t<field_type>;
			return std::array{
				std::define_static_string(array_row<field_type>(
					attributes, std::make_index_sequence<std::rank_v<field_type>>{})),
				std::define_static_string(type_row<element_type>())
			};
		} else {
			return std::array{std::define_static_string(type_row<field_type>(attributes))};
		}
	}

	template <bool Topic, std::size_t... I>
	static consteval auto build(std::index_sequence<I...>) {
		constexpr auto size{1 + static_cast<std::size_t>(has_enum_discriminator()) +
			(std::size_t{0} + ... + std::tuple_size_v<decltype(field_at<I>())>)};

		std::array<const char*, size> metadata{std::define_static_string(header<Topic>())};
		std::size_t next{1};

		if constexpr (has_enum_discriminator()){
			using disc = typename decltype(discriminator_type())::type;
			metadata[next++] = std::define_static_string(type_row<disc>());
		}

		[[maybe_unused]] auto append{[&](const auto& rows) {
			for (const char* row : rows) {
				metadata[next++] = row;
			}
		}};
		(append(field_at<I>()), ...);

		return metadata;
	}

	template <std::size_t... I>
	static bool refer_fields(dds_TypeSupport* parent, std::index_sequence<I...>) {
		std::array<dds_TypeSupport*, sizeof...(I) + has_enum_discriminator() + has_base()> referred{};
		std::size_t count{0};

		if constexpr (has_base()) {
			using base = typename decltype(base_type())::type;
			auto* child{type_support<base>::template handle_impl<false>()};

			if (!child ||
				dds_TypeSupport_early_refer_to_type(parent, child) != dds_RETCODE_OK) {
				return false;
			}

			referred[count++] = child;
		}

		if constexpr (has_enum_discriminator()){
			using disc = typename decltype(discriminator_type())::type;
			auto* child{detail::enumerator::enum_type_support<disc>()};

			if (!child || dds_TypeSupport_early_refer_to_type(parent,child) != dds_RETCODE_OK){
				return false;
			}

			referred[count++] = child;
		}

		[[maybe_unused]] auto refer{[&]<std::size_t Index>() {
			constexpr auto member{field_member<Index>()};
			using field_type = detail::annotation::field_value_t<member>;
			using field_or_array_element = std::remove_cv_t<std::remove_all_extents_t<field_type>>;
			using dependency_type =
			    typename decltype(detail::sequence::element_or_self<field_or_array_element>())::type;

			dds_TypeSupport* child;
			if constexpr (std::is_enum_v<dependency_type>) {
				child = detail::enumerator::enum_type_support<dependency_type>();
			} else if constexpr (detail::supported_type<dependency_type>) {
				child = type_support<dependency_type>::template handle_impl<false>();
			} else {
				return true;
			}

			if (!child) {
				return false;
			}

			for (std::size_t j{0}; j < count; ++j) {
				if (referred[j] == child) {
					return true;
				}
			}

			dds_ReturnCode_t retcode{dds_TypeSupport_early_refer_to_type(parent, child)};
			if (retcode != dds_RETCODE_OK) {
				return false;
			}

			referred[count++] = child;

			return true;
		}};

		return (refer.template operator()<I>() && ...);
	}

	template <bool Topic>
	static consteval auto make_metadata() {
		return build<Topic>(std::make_index_sequence<member_count()>{});
	}
};
} // namespace dds::static_reflection

namespace dds::static_reflection::detail::sequence {
template <utils::fixed_string Alias, typename Original, std::uint32_t Max>
struct native<::dds::static_reflection::type_def<Alias, Original, Max>>
    : std::conditional_t<std::is_bounded_array_v<Original> || is_sequence<Original>,
                         std::type_identity<dds_DataSeq>,
                         native<Original>> {};
}

#if __has_include(<gurumdds/cpp/topic/TopicTraits.hpp>)
#include <gurumdds/cpp/topic/TopicTraits.hpp>

namespace dds::topic {
template <::dds::static_reflection::detail::is_idl T>
struct is_topic_type<T> {
    enum { value = 1 };
};

template <::dds::static_reflection::detail::is_idl T>
struct topic_type_support<T> {
    static dds_TypeSupport* ref() {
        return ::dds::static_reflection::type_support<T>{}.handle();
    }
};

template <::dds::static_reflection::detail::is_idl T>
struct topic_type_name<T> {
    static std::string value() {
        return std::string{
            ::dds::static_reflection::detail::utils::get_typename<T>()
        };
    }
};
} // namespace dds::topic
#endif
