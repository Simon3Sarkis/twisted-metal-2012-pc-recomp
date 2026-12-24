// What the game's hints say to a player with keyboard and mouse. A sentence like "press L3 while pushing the left stick" cannot be turned into one about keys word by word, so those about sticks, about two buttons
// at once and about buttons that have several jobs are written here, by the number they have in the game's lists of texts. {name}: the first key of that action of the input layer (its names in input_options.cpp).
// All other texts keep their words, and only the names of the buttons in them change (pictures::words). English, French, Spanish. Only for button_pictures.cpp.
#pragma once
#include "input.h"
namespace tmx::rt {
struct Said { u16 id[5]; const wchar_t* text[3]; };                   // no text: the game's own names no button
static const Said kSaid[] = {
    // Left empty in the public source: the full table repeats sentences of the game. Fill in your own: { { number of the text }, { L"English", L"French", L"Spanish" } }.
    { { 0 }, { nullptr, nullptr, nullptr } },
};
// The game's own message when the controller is gone, for all sets: the keyboard is there too. Only if it plays for the same player
static const u16 LOST = 208; static const wchar_t* const kLost[3] = { L"Controller connection lost.\nReconnect it, or press a key to continue.", L"Connexion avec la manette perdue.\nReconnectez-la, ou appuyez sur une touche.", L"Se ha perdido la conexión con el mando.\nVuelve a conectarlo o pulsa una tecla." };
// Those of the texts with only button names in them that are not about driving a car with the layout Classic: where the buttons are looked up
struct Place_ { u16 from, to; input::Where where; input::Scheme scheme; };
static const Place_ kAbout[] = {
    { 655, 655, input::IN_MENU, input::CLASSIC }, { 1105, 1105, input::IN_MENU, input::CLASSIC }, { 1348, 1348, input::IN_MENU, input::CLASSIC }, { 3176, 3177, input::IN_MENU, input::CLASSIC }, { 3272, 3275, input::IN_MENU, input::CLASSIC },
    { 16253, 16253, input::IN_HELICOPTER, input::CLASSIC }, { 17097, 17097, input::AT_GUN, input::CLASSIC },
    { 16006, 16006, input::IN_CAR, input::RACE }, { 16025, 16025, input::IN_CAR, input::RACE }, { 16033, 16033, input::IN_CAR, input::RACE }, { 16044, 16044, input::IN_CAR, input::RACE }, { 16054, 16056, input::IN_CAR, input::RACE }, { 16066, 16066, input::IN_CAR, input::RACE }, { 16084, 16084, input::IN_CAR, input::RACE }, { 16176, 16177, input::IN_CAR, input::RACE }, { 16283, 16283, input::IN_CAR, input::RACE },
};
}
