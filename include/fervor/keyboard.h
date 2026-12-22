#pragma once

#include "core.h"

#include <optional>

namespace fervor
{
namespace keyboard
{

// A physical position on the keyboard, named after the key at that position on
// a US layout.
enum class Scancode
{
	Unknown, A, B, C, D, E, F, G, H, I, J, K, L, M, N, O, P, Q, R, S, T, U, V, W, X, Y, Z,
	Digit1, Digit2, Digit3, Digit4, Digit5, Digit6, Digit7, Digit8, Digit9, Digit0, Return,
	Escape, Backspace, Tab, Space, Minus, Equals, LeftBracket, RightBracket, Backslash,
	NonUSHash, Semicolon, Apostrophe, Grave, Comma, Period, Slash, CapsLock, F1, F2, F3, F4, F5,
	F6, F7, F8, F9, F10, F11, F12, PrintScreen, ScrollLock, Pause, Insert, Home, PageUp, Delete,
	End, PageDown, Right, Left, Down, Up, NumLock, KpDivide, KpMultiply, KpMinus, KpPlus,
	KpEnter, Kp1, Kp2, Kp3, Kp4, Kp5, Kp6, Kp7, Kp8, Kp9, Kp0, KpPeriod, NonUSBackslash,
	Application, Power, KpEquals, F13, F14, F15, F16, F17, F18, F19, F20, F21, F22, F23, F24,
	Execute, Help, Menu, Select, Stop, Again, Undo, Cut, Copy, Paste, Find, Mute, VolumeUp,
	VolumeDown, KpComma, KpEqualsAS400, International1, International2, International3,
	International4, International5, International6, International7, International8,
	International9, Lang1, Lang2, Lang3, Lang4, Lang5, Lang6, Lang7, Lang8, Lang9, AltErase,
	SysReq, Cancel, Clear, Prior, Return2, Separator, Out, Oper, ClearAgain, CrSel, ExSel, Kp00,
	Kp000, ThousandsSeparator, DecimalSeparator, CurrencyUnit, CurrencySubunit, KpLeftParen,
	KpRightParen, KpLeftBrace, KpRightBrace, KpTab, KpBackspace, KpA, KpB, KpC, KpD, KpE, KpF,
	KpXor, KpPower, KpPercent, KpLess, KpGreater, KpAmpersand, KpDoubleAmpersand, KpVerticalBar,
	KpDoubleVerticalBar, KpColon, KpHash, KpSpace, KpAt, KpExclamation, KpMemStore, KpMemRecall,
	KpMemClear, KpMemAdd, KpMemSubtract, KpMemMultiply, KpMemDivide, KpPlusMinus, KpClear,
	KpClearEntry, KpBinary, KpOctal, KpDecimal, KpHexadecimal, LeftCtrl, LeftShift, LeftAlt,
	LeftGui, RightCtrl, RightShift, RightAlt, RightGui, Mode, AudioNext, AudioPrev, AudioStop,
	AudioPlay, AudioMute, MediaSelect, AppSearch, AppHome, AppBack, AppForward, AppStop,
	AppRefresh, AppBookmarks, Eject, Sleep,
};
FERVOR_ENUM(Scancode);

constexpr int fromScancode(Scancode scancode)
{
	return (int) scancode | (1 << 30);
}

// A key on the user's current keyboard layout.
enum class Key
{
	Unknown = 0,
	Return = '\r',
	Escape = '\x1B',
	Backspace = '\b',
	Tab = '\t',
	Space = ' ',
	Exclamation = '!',
	DoubleQuote = '"',
	Hash = '#',
	Percent = '%',
	Dollar = '$',
	Ampersand = '&',
	Quote = '\'',
	LeftParen = '(',
	RightParen = ')',
	Asterisk = '*',
	Plus = '+',
	Comma = ',',
	Minus = '-',
	Period = '.',
	Slash = '/',
	Digit0 = '0',
	Digit1 = '1',
	Digit2 = '2',
	Digit3 = '3',
	Digit4 = '4',
	Digit5 = '5',
	Digit6 = '6',
	Digit7 = '7',
	Digit8 = '8',
	Digit9 = '9',
	Colon = ':',
	Semicolon = ';',
	Less = '<',
	Equals = '=',
	Greater = '>',
	Question = '?',
	At = '@',
	LeftBracket = '[',
	Backslash = '\\',
	RightBracket = ']',
	Caret = '^',
	Underscore = '_',
	Backquote = '`',
	A = 'a',
	B = 'b',
	C = 'c',
	D = 'd',
	E = 'e',
	F = 'f',
	G = 'g',
	H = 'h',
	I = 'i',
	J = 'j',
	K = 'k',
	L = 'l',
	M = 'm',
	N = 'n',
	O = 'o',
	P = 'p',
	Q = 'q',
	R = 'r',
	S = 's',
	T = 't',
	U = 'u',
	V = 'v',
	W = 'w',
	X = 'x',
	Y = 'y',
	Z = 'z',
	Delete = '\x7F',
	CapsLock = fromScancode(Scancode::CapsLock),
	F1 = fromScancode(Scancode::F1),
	F2 = fromScancode(Scancode::F2),
	F3 = fromScancode(Scancode::F3),
	F4 = fromScancode(Scancode::F4),
	F5 = fromScancode(Scancode::F5),
	F6 = fromScancode(Scancode::F6),
	F7 = fromScancode(Scancode::F7),
	F8 = fromScancode(Scancode::F8),
	F9 = fromScancode(Scancode::F9),
	F10 = fromScancode(Scancode::F10),
	F11 = fromScancode(Scancode::F11),
	F12 = fromScancode(Scancode::F12),
	PrintScreen = fromScancode(Scancode::PrintScreen),
	ScrollLock = fromScancode(Scancode::ScrollLock),
	Pause = fromScancode(Scancode::Pause),
	Insert = fromScancode(Scancode::Insert),
	Home = fromScancode(Scancode::Home),
	PageUp = fromScancode(Scancode::PageUp),
	End = fromScancode(Scancode::End),
	PageDown = fromScancode(Scancode::PageDown),
	Right = fromScancode(Scancode::Right),
	Left = fromScancode(Scancode::Left),
	Down = fromScancode(Scancode::Down),
	Up = fromScancode(Scancode::Up),
	NumLock = fromScancode(Scancode::NumLock),
	KpDivide = fromScancode(Scancode::KpDivide),
	KpMultiply = fromScancode(Scancode::KpMultiply),
	KpMinus = fromScancode(Scancode::KpMinus),
	KpPlus = fromScancode(Scancode::KpPlus),
	KpEnter = fromScancode(Scancode::KpEnter),
	Kp1 = fromScancode(Scancode::Kp1),
	Kp2 = fromScancode(Scancode::Kp2),
	Kp3 = fromScancode(Scancode::Kp3),
	Kp4 = fromScancode(Scancode::Kp4),
	Kp5 = fromScancode(Scancode::Kp5),
	Kp6 = fromScancode(Scancode::Kp6),
	Kp7 = fromScancode(Scancode::Kp7),
	Kp8 = fromScancode(Scancode::Kp8),
	Kp9 = fromScancode(Scancode::Kp9),
	Kp0 = fromScancode(Scancode::Kp0),
	KpPeriod = fromScancode(Scancode::KpPeriod),
	KpComma = fromScancode(Scancode::KpComma),
	KpEquals = fromScancode(Scancode::KpEquals),
	Application = fromScancode(Scancode::Application),
	Power = fromScancode(Scancode::Power),
	F13 = fromScancode(Scancode::F13),
	F14 = fromScancode(Scancode::F14),
	F15 = fromScancode(Scancode::F15),
	F16 = fromScancode(Scancode::F16),
	F17 = fromScancode(Scancode::F17),
	F18 = fromScancode(Scancode::F18),
	F19 = fromScancode(Scancode::F19),
	F20 = fromScancode(Scancode::F20),
	F21 = fromScancode(Scancode::F21),
	F22 = fromScancode(Scancode::F22),
	F23 = fromScancode(Scancode::F23),
	F24 = fromScancode(Scancode::F24),
	Execute = fromScancode(Scancode::Execute),
	Help = fromScancode(Scancode::Help),
	Menu = fromScancode(Scancode::Menu),
	Select = fromScancode(Scancode::Select),
	Stop = fromScancode(Scancode::Stop),
	Again = fromScancode(Scancode::Again),
	Undo = fromScancode(Scancode::Undo),
	Cut = fromScancode(Scancode::Cut),
	Copy = fromScancode(Scancode::Copy),
	Paste = fromScancode(Scancode::Paste),
	Find = fromScancode(Scancode::Find),
	Mute = fromScancode(Scancode::Mute),
	VolumeUp = fromScancode(Scancode::VolumeUp),
	VolumeDown = fromScancode(Scancode::VolumeDown),
	AltErase = fromScancode(Scancode::AltErase),
	SysReq = fromScancode(Scancode::SysReq),
	Cancel = fromScancode(Scancode::Cancel),
	Clear = fromScancode(Scancode::Clear),
	Prior = fromScancode(Scancode::Prior),
	Return2 = fromScancode(Scancode::Return2),
	Separator = fromScancode(Scancode::Separator),
	Out = fromScancode(Scancode::Out),
	Oper = fromScancode(Scancode::Oper),
	ClearAgain = fromScancode(Scancode::ClearAgain),
	ThousandsSeparator = fromScancode(Scancode::ThousandsSeparator),
	DecimalSeparator = fromScancode(Scancode::DecimalSeparator),
	CurrencyUnit = fromScancode(Scancode::CurrencyUnit),
	CurrencySubunit = fromScancode(Scancode::CurrencySubunit),
	LeftCtrl = fromScancode(Scancode::LeftCtrl),
	LeftShift = fromScancode(Scancode::LeftShift),
	LeftAlt = fromScancode(Scancode::LeftAlt),
	LeftGui = fromScancode(Scancode::LeftGui),
	RightCtrl = fromScancode(Scancode::RightCtrl),
	RightShift = fromScancode(Scancode::RightShift),
	RightAlt = fromScancode(Scancode::RightAlt),
	RightGui = fromScancode(Scancode::RightGui),
	Mode = fromScancode(Scancode::Mode),
	AudioNext = fromScancode(Scancode::AudioNext),
	AudioPrev = fromScancode(Scancode::AudioPrev),
	AudioStop = fromScancode(Scancode::AudioStop),
	AudioPlay = fromScancode(Scancode::AudioPlay),
	AudioMute = fromScancode(Scancode::AudioMute),
	MediaSelect = fromScancode(Scancode::MediaSelect),
	AppSearch = fromScancode(Scancode::AppSearch),
	AppHome = fromScancode(Scancode::AppHome),
	AppBack = fromScancode(Scancode::AppBack),
	AppForward = fromScancode(Scancode::AppForward),
	AppStop = fromScancode(Scancode::AppStop),
	AppRefresh = fromScancode(Scancode::AppRefresh),
	AppBookmarks = fromScancode(Scancode::AppBookmarks),
	Eject = fromScancode(Scancode::Eject),
	Sleep = fromScancode(Scancode::Sleep),
};
FERVOR_ENUM(Key);

enum class ModifierKey
{
	NumLock, CapsLock, ScrollLock, Mode,
};
FERVOR_ENUM(ModifierKey);

// These return true if any of the given keys are held down.
FERVOR_API bool isDown(const std::vector<Key> &keys);
FERVOR_API bool isScancodeDown(const std::vector<Scancode> &scancodes);

template <typename... Keys>
bool isDown(Key key, Keys... keys)
{
	return isDown(std::vector<Key>{key, keys...});
}

template <typename... Scancodes>
bool isScancodeDown(Scancode scancode, Scancodes... scancodes)
{
	return isScancodeDown(std::vector<Scancode>{scancode, scancodes...});
}

// Returns whether a lock is turned on.
FERVOR_API bool isModifierActive(ModifierKey key);

FERVOR_API Scancode getScancodeFromKey(Key key);
FERVOR_API Key getKeyFromScancode(Scancode scancode);

FERVOR_API void setKeyRepeat(bool enable);
FERVOR_API bool hasKeyRepeat();
// The rectangle is where text appears, which helps to place an on-screen
// keyboard.
FERVOR_API void setTextInput(bool enable);
FERVOR_API void setTextInput(bool enable, const Rect &area);
FERVOR_API bool hasTextInput();
FERVOR_API bool hasScreenKeyboard();
FERVOR_API bool isScreenKeyboardVisible();

}
}
