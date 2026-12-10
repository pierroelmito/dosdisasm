
#include "ui.hpp"

#if ENABLE_GUI

#include <regex>

#include <boost/algorithm/string.hpp>
#include <boost/lexical_cast.hpp>

#include <raylib.h>

using Key = std::pair<KeyboardKey, bool>;

struct Dim {
	int w {};
	int h {};
	int rows {};
};

template <int SZ, int BPP>
struct Sprite {
	static constexpr size_t bits = SZ * SZ * BPP;
	static constexpr size_t bytes = bits / 8;
	static_assert(bits % 8 == 0);
	Texture tex {};
	bool valid {};
	void init()
	{
		TraceLog(LOG_INFO, "Length: %d", bytes);
		Image img = GenImageColor(SZ, SZ, WHITE);
		tex = LoadTextureFromImage(img);
		UnloadImage(img);
	}
};

struct Assets {
	Font fnt {};
	float sz { 22.0f };
	float fwidth {};
	std::tuple<
		Sprite<8, 2>,
		Sprite<8, 4>,
		Sprite<8, 8>,
		Sprite<16, 2>,
		Sprite<16, 4>,
		Sprite<16, 8>>
		sprites {};
};

template <typename F, typename T, size_t... I>
void ForEachI(T& tuple, F&& f, std::integer_sequence<size_t, I...>)
{
	int tmp[] = { (f(std::get<I>(tuple)), 0)... };
	(void)tmp;
}

template <typename F, typename... T>
void ForEach(std::tuple<T...>& tuple, F&& f)
{
	ForEachI(tuple, std::move(f), std::make_index_sequence<sizeof...(T)> {});
}

template <typename... T>
int GuiPrintf(Assets& asst, Dim, int x, int y, Color c, const char* fmt, T... args)
{
	char buffer[512] {};
	const int r = snprintf(buffer, sizeof(buffer), fmt, args...);
	DrawTextEx(asst.fnt, buffer, { x * asst.fwidth, 2 + y * asst.sz }, asst.sz, 0, c);
	return r;
}

inline Color ColFromCt(CType ct)
{
	switch (ct) {
	case CType::Code:
		return WHITE;
	case CType::Db:
		return RED;
	case CType::Dup:
		return BLUE;
	case CType::Str:
		return GREEN;
	case CType::Ret:
		return YELLOW;
	}
	return BLACK;
}

void GuiMainDrawLine(UiCtx& ctx, Assets& asst, Dim d, int y, int icode)
{
	const auto& o = ctx.l[icode];

	const int xNum = 0;
	const int xOld = xNum + 5;
	const int xNew = xOld + 13;
	const int xLabel = xNew + 13;
	const int xCode = xLabel + 18;

	const bool highlight = ctx.jumpTo && o.ra == ctx.jumpTo;
	const auto tcol = ColFromCt(o.ct);

	if (icode == int(ctx.loc.s)) {
		DrawRectangleRec({ 0, y * asst.sz, float(d.w), asst.sz }, RED);
	} else {
		if (icode % 2 == 0)
			DrawRectangleRec({ 0, y * asst.sz, float(d.w), asst.sz }, BLACK);
	}
	if (highlight) {
		DrawRectangleRec({ 0, y * asst.sz, float(d.w), 1 }, WHITE);
		DrawRectangleRec({ 0, (y + 1) * asst.sz - 1, float(d.w), 1 }, WHITE);
	}

	GuiPrintf(asst, d, xNum, y, YELLOW, "%04d", icode);

	const int maxSz = 6;
	const auto* start = &ctx.content[o.ra - ctx.refAddress];
	if (o.sz > maxSz) {
		GuiPrintf(asst, d, xOld, y, WHITE, "...");
	} else {
		for (int i = 0; i < maxSz; ++i) {
			if (i < int(o.sz)) {
				GuiPrintf(asst, d, xOld + 2 * i, y, WHITE, "%02X", start[i]);
			} else {
				break;
			}
		}
	}
	if (o.sz > maxSz) {
		GuiPrintf(asst, d, xNew, y, GREEN, "...");
	} else {
		for (int i = 0; i < maxSz; ++i) {
			if (i < int(o.sz) && o.ra - ctx.refAddress + i < ctx.rebuild.size()) {
				const auto b = ctx.rebuild[o.ra - ctx.refAddress + i];
				const bool same = start[i] == b;
				auto col = same ? GREEN : RED;
				GuiPrintf(asst, d, xNew + 2 * i, y, col, "%02X", b);
			} else {
				break;
			}
		}
	}

	if (o.label.empty()) {
		GuiPrintf(asst, d, xLabel, y, WHITE, "%04X", o.ra);
	} else {
		GuiPrintf(asst, d, xLabel, y, MAGENTA, "%-16.16s: ", o.label.c_str());
	}

	const int sz = GuiPrintf(asst, d, xCode, y, tcol, "%s", o.asmc.c_str());
	if (!o.comment.empty())
		GuiPrintf(asst, d, xCode + sz, y, GREEN, " ; %s", o.comment.c_str());
}

void GuiMainDraw(UiCtx& ctx, Assets& asst, Dim d, int reserved, const std::array<std::string, Action::Count>& keyNames)
{
	ctx.actions.clear();
	const auto* current = ctx.loc.s < ctx.l.size() ? &ctx.l[ctx.loc.s] : nullptr;
	const std::string status = SetActions(ctx, current);
	const int count = int(d.h / asst.sz);

	{
		DrawRectangleRec({ 0, 0, float(d.w), asst.sz }, BLUE);
		int x = GuiPrintf(asst, d, 0, 0, WHITE, "%s", ctx.binFilename.c_str());
		for (const auto& h : ctx.header) {
			x += GuiPrintf(asst, d, x, 0, WHITE, " - %s", h.c_str());
		}
	}

	for (int icode = ctx.loc.start; icode - int(ctx.loc.start) < count - 2 - reserved; ++icode) {
		if (icode < int(ctx.l.size()))
			GuiMainDrawLine(ctx, asst, d, 1 + icode - int(ctx.loc.start), icode);
	}

	if (ctx.state == UiState::Code) {
		DrawRectangleRec({ 0, (d.rows - 1) * asst.sz, float(d.w), asst.sz }, BLUE);
		int x = GuiPrintf(asst, d, 0, count - 1, WHITE, "%s", "status");
		for (const auto& a : ctx.actions) {
			const auto action = std::get<0>(a);
			x += GuiPrintf(asst, d, x, count - 1, WHITE, " | %s : %s", keyNames[action].c_str(), actionLabels[action]);
		}
	} else if (ctx.state == UiState::Edit) {
		DrawRectangleRec({ 0, (d.rows - 1) * asst.sz, float(d.w), asst.sz }, DARKGREEN);
		GuiPrintf(asst, d, 0, count - 1, WHITE, "> %s", ctx.line.c_str());
	}

	{
		int i {};
		ForEach(asst.sprites, [&](auto& sp) {
			if (sp.valid) {
				DrawTexture(sp.tex, d.w - 32, 100 + 32 * i++, WHITE);
			}
		});
	}
}

void HandleInputs(const UiCtxParams&, UiCtx& ctx, const std::map<Key, Action>& actionMap, size_t rh, const std::function<void(const std::string&)>& fn)
{
	if (ctx.state == UiState::Code) {
		if (IsKeyPressed(KEY_ENTER)) {
			ctx.line = {};
			ctx.state = UiState::Edit;
		} else {
			std::optional<Action> action {};
			const bool shiftDown = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
			for (const auto& [key, act] : actionMap) {
				if (key.second == shiftDown) {
					if (IsKeyPressed(key.first) || IsKeyPressedRepeat(key.first)) {
						action = act;
						break;
					}
				}
			}
			if (action) {
				if (!BaseAction(ctx, *action, rh)) {
					for (const auto& [ak, fn] : ctx.actions) {
						if (*action == ak) {
							TraceLog(LOG_INFO, "action: %d (SHIFT: %s)", int(ak), shiftDown ? "1" : "0");
							ctx.as.add(fn, ctx);
							break;
						}
					}
				}
				if (CheckRecompile(ctx)) {
					for (const auto& line : ctx.nasmErrors) {
						TraceLog(LOG_INFO, "%s", line.c_str());
					}
				}
			}
			{
				ctx.loc.start = std::min(ctx.loc.start, ctx.loc.s);
				if (ctx.loc.s > ctx.loc.start + rh)
					ctx.loc.start = ctx.loc.s - rh;
			}
		}
	} else if (ctx.state == UiState::Edit) {
		int key {};
		while ((key = GetKeyPressed()) != 0) {
			if (ctx.state != UiState::Edit)
				continue;
			if (key == KEY_ENTER) {
				ctx.state = UiState::Code;
				fn(ctx.line);
			} else if (key == KEY_ESCAPE) {
				ctx.state = UiState::Code;
			} else if (key == KEY_BACKSPACE) {
				if (!ctx.line.empty())
					ctx.line.resize(ctx.line.size() - 1);
			} else if (key == KEY_SPACE) {
				ctx.line.push_back(' ');
			} else {
				auto* kn = GetKeyName(key);
				if (kn != nullptr)
					ctx.line += kn;
			}
		}
	}
}

void Gui(const UiCtxParams& params)
{
	Assets asst {};
	UiCtx ctx(params);

	InitWindow(800, 600, "dosdisasm");
	SetWindowState(FLAG_VSYNC_HINT);
	SetTargetFPS(60);
	SetExitKey(KEY_NULL);

	asst.fnt = LoadFontEx("ProggyClean.ttf", 22, nullptr, 0);
	asst.fwidth = MeasureTextEx(asst.fnt, "w", 22, 0).x;

	const std::regex re(R"([a-z\.]+:(\d+): error:.*)");

	while (ctx.dirty) {
		CheckRecompile(ctx);
		for (const auto& l : ctx.nasmErrors) {
			TraceLog(LOG_INFO, "%s", l.c_str());
			std::smatch m;
			if (std::regex_match(l, m, re)) {
				try {
					const auto e = boost::lexical_cast<int>(m[1].str());
					auto raa = ctx.l[e - 2].ra;
					auto rab = raa - ctx.refAddress;
					printf("Err: %s -> '%d' %lx\n", l.c_str(), e, raa);
					const std::pair<size_t, size_t> pos { rab, 0 };
					auto its = std::lower_bound(ctx.meta.skips.begin(), ctx.meta.skips.end(), pos);
					ctx.meta.skips.insert(its, { rab, 1 });
					ctx.dirty = true;
				} catch (...) {
				}
				break;
			} else {
				printf("Ok: %s\n", l.c_str());
			}
		}
	}

	ForEach(asst.sprites, [](auto& sp) {
		sp.init();
	});

	/*
	for (int i = 0; i < 2; ++i) {
		const auto sz = 8 * (1 + i);
		Image img = GenImageColor(sz, sz, WHITE);
		for (int j = 0; j < 3; ++j) {
			asst.tex[i * 3 + j] = LoadTextureFromImage(img);
		}
		UnloadImage(img);
	}
	*/

	auto GetKeyLabel = [](Key key) -> std::string {
		if (key.first >= KEY_A && key.first <= KEY_Z) {
			const char b = key.second ? 'A' : 'a';
			const char c = b + (int(key.first) - int(KEY_A));
			return std::string(1, c);
		}
		switch (key.first) {
		case KEY_KP_ADD:
			return "+";
		case KEY_KP_SUBTRACT:
			return "-";
		default:
			break;
		}
		return "";
	};

	const std::map<Key, Action> actionMap = {
		{ { KEY_UP, false }, Action::MoveUp },
		{ { KEY_DOWN, false }, Action::MoveDown },
		{ { KEY_LEFT, false }, Action::PageUp },
		{ { KEY_RIGHT, false }, Action::PageDown },
		{ { KEY_KP_ADD, false }, Action::SkExpand },
		{ { KEY_KP_SUBTRACT, false }, Action::SkShrink },
		{ { KEY_S, false }, Action::SkShiftRight },
		{ { KEY_S, true }, Action::SkShiftLeft },
		{ { KEY_X, false }, Action::SkRemove },
		{ { KEY_C, false }, Action::SkAdd },
		{ { KEY_U, false }, Action::Undo },
		{ { KEY_U, true }, Action::Redo },
	};

	std::array<std::string, Action::Count> actionKeys;
	for (const auto& [key, action] : actionMap) {
		actionKeys[action] = GetKeyLabel(key);
	}

	std::sort(ctx.meta.skips.begin(), ctx.meta.skips.end());

	const Color clearColor(25, 25, 25, 255);
	bool stop {};

	const std::function<void(const std::string&)> handleCommand = [&](const std::string& line) {
		std::vector<std::string> tokens;
		boost::algorithm::split(tokens, line, boost::is_any_of(" "), boost::token_compress_on);
		if (!tokens.empty()) {
			const auto* current = ctx.loc.s < ctx.l.size() ? &ctx.l[ctx.loc.s] : nullptr;
			if (tokens[0] == "q") {
				stop = true;
			} else if (tokens[0] == "r") {
				if (tokens.size() == 2) {
					try {
						auto nv = boost::lexical_cast<unsigned int>(tokens[1]);
						TraceLog(LOG_INFO, "Changing ref address to %d", nv);
						ChangeRefAddress(ctx, nv);
					} catch (...) {
					}
				}
			} else if (tokens[0] == "l") {
				if (current && tokens.size() == 2) {
					std::optional<std::string> oldLabel {};
					if (auto itf = ctx.meta.labels.find(current->ra); itf != ctx.meta.labels.end())
						oldLabel = itf->second;
					std::string newLabel = tokens[1];
					ctx.as.add([loc = ctx.loc, ra = current->ra, newLabel, oldLabel](bool d, UiCtx& ctx) {
						ctx.loc = loc;
						if (d) {
							ctx.meta.labels[ra] = newLabel;
						} else {
							if (oldLabel) {
								ctx.meta.labels[ra] = *oldLabel;
							} else {
								ctx.meta.labels.erase(ra);
							}
						}
						ctx.dirty = true;
					},
						ctx);
				}
			}
		}
		CheckRecompile(ctx);
	};

	while (!stop && !WindowShouldClose()) {
		const Dim d {
			GetScreenWidth(),
			GetScreenHeight(),
			int(GetScreenHeight() / asst.sz)
		};
		const int r = 0;
		const auto rh = size_t(d.rows - 3 - r);
		HandleInputs(params, ctx, actionMap, rh, handleCommand);
		BeginDrawing();
		ClearBackground(clearColor);
		GuiMainDraw(ctx, asst, d, r, actionKeys);
		EndDrawing();
	}
	CloseWindow();
}

#endif
