#include "ui.hpp"

namespace ui {

void Ui::choose(uint32_t now) {
    const Heater state = heater(now);
    pending_ = model::allowed(state);
    if (pending_ != Request::None) {
        yes_ = pending_ == Request::Stop; // Starting must be a deliberate choice.
        screen_ = Screen::Confirm;
    } else if (!contact(now)) {
        show(Message::NoContact);
    } else if (state == Heater::Cooling) {
        show(Message::Cooling);
    } else if (state == Heater::Fault) {
        show(Message::Fault);
    } else {
        show(Message::UnknownStatus);
    }
}

void Ui::press(Button button, uint32_t now) {
    update(now);
    lastPress_ = now;
    switch (screen_) {
    case Screen::Asleep: // The first press only turns on the display.
        screen_ = Screen::Status;
        break;
    case Screen::Status:
    case Screen::Values:
        if (button == Button::Ok) choose(now);
        else screen_ = screen_ == Screen::Status ? Screen::Values : Screen::Status;
        break;
    case Screen::Confirm:
        if (button != Button::Ok) {
            yes_ = !yes_;
        } else if (yes_) {
            request_ = pending_;
            sentAt_ = now;
            screen_ = Screen::Waiting;
        } else {
            screen_ = Screen::Status;
        }
        break;
    case Screen::Waiting: // No new command until the last one is settled.
        break;
    case Screen::Message:
        screen_ = Screen::Status;
        break;
    }
}

void Ui::update(uint32_t now) {
    const Heater state = heater(now);

    // The state can change while the question is shown, for example from the heater's own panel.
    if (screen_ == Screen::Confirm && model::allowed(state) != pending_) screen_ = Screen::Status;

    if (screen_ == Screen::Waiting) {
        const bool done = pending_ == Request::Start
                              ? state == Heater::Starting || state == Heater::Running
                              : state == Heater::Cooling || state == Heater::Off;
        if (done) {
            screen_ = Screen::Status;
            lastPress_ = now;
        } else if (now - sentAt_ >= ReactionMs) {
            show(Message::NoReaction);
            lastPress_ = now;
        }
    }

    // A new fault is shown even if the display is off.
    if (state == Heater::Fault && previous_ != Heater::Fault) {
        show(Message::Fault);
        lastPress_ = now;
    }
    // Lost contact in between does not make the same fault new. The remote asks rarely when asleep.
    if (contact(now)) previous_ = state;

    if (screen_ != Screen::Waiting && screen_ != Screen::Asleep && now - lastPress_ >= SleepMs)
        screen_ = Screen::Asleep;
}

void Ui::reject(uint32_t now) {
    if (screen_ != Screen::Waiting) return;
    show(Message::Rejected);
    lastPress_ = now;
}

Request Ui::takeRequest() {
    const Request request = request_;
    request_ = Request::None;
    return request;
}

} // namespace ui
