
#pragma once

#include "dosdisasm.hpp"
#include "dumper.hpp"

enum Action : size_t {
	Quit,
	MoveUp,
	MoveDown,
	PageUp,
	PageDown,
	Write,
	Read,
	SkExpand,
	SkShrink,
	SkShiftRight,
	SkShiftLeft,
	SkRemove,
	SkAdd,
	Undo,
	Redo,
	Count,
};

constexpr const char* const actionLabels[Action::Count] = {
	"",
	"",
	"",
	"",
	"",
	"write",
	"read",
	"expand",
	"shrink",
	"shift right",
	"shift left",
	"remove skip",
	"add skip",
	"undo",
	"redo",
};

template <typename... T>
struct ActionStack {
	using Action = std::function<void(bool, T...)>;
	std::vector<Action> actions;
	size_t index {};
	void add(Action a, T... params)
	{
		actions.resize(index);
		actions.emplace_back(a)(true, params...);
		index++;
	}
	void undo(T... params)
	{
		if (index > 0)
			actions[--index](false, params...);
	}
	void redo(T... params)
	{
		if (index < actions.size())
			actions[index++](true, params...);
	}
};

struct Loc {
	size_t start {};
	size_t s {};
};

struct UiCtx {
	UiCtx(const UiCtxParams& params);

	using As = ActionStack<UiCtx&>;
	As as {};

	UiState state { UiState::Code };
	std::string line;

	std::string binFilename {};
	std::string workFilename {};
	std::vector<std::string> header {};

	ZyanU64 refAddress {};
	const Content& content;
	Content rebuild;
	MetaData meta;
	bool dirty { true };

	Listing l;

	Loc loc {};
	std::vector<std::tuple<Action, As::Action>> actions {};
	std::optional<ZyanU64> jumpTo {};
	std::optional<ZyanU64> jumpFrom {};

	std::vector<std::string> nasmErrors {};
};

bool CheckRecompile(UiCtx& ctx);

std::optional<size_t> GetNearestSkipIndex(UiCtx& ctx, ZyanU64 ra);
std::optional<size_t> GetSkipIndex(UiCtx& ctx, ZyanU64 ra);
std::optional<size_t> GetCurrentSkipIndex(UiCtx& ctx);
void ChangeRefAddress(UiCtx& ctx, ZyanU64 ra);

std::string SetActions(UiCtx& ctx, const Item* current);
bool BaseAction(UiCtx& ctx, Action a, size_t rh);
