#include "ui.hpp"

namespace ui {

// Originalkontrollen har samma knapp för start och stopp. Därför får bara det kommando väljas
// som passar värmarens status.
Request Ui::allowed(Heater heater) {
    switch (heater) {
    case Heater::Off: return Request::Start;
    case Heater::Starting:
    case Heater::Running: return Request::Stop;
    default: return Request::None;
    }
}

void Ui::choose(uint32_t now) {
    const Heater state = heater(now);
    pending_ = allowed(state);
    if (pending_ != Request::None) {
        yes_ = pending_ == Request::Stop; // En start ska vara ett medvetet val.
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
    case Screen::Asleep: // Första trycket tänder bara skärmen.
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
    case Screen::Waiting: // Inget nytt kommando förrän det förra är avgjort.
        break;
    case Screen::Message:
        screen_ = Screen::Status;
        break;
    }
}

void Ui::update(uint32_t now) {
    const Heater state = heater(now);

    // Statusen kan ändras medan frågan visas, till exempel från värmarens egen panel.
    if (screen_ == Screen::Confirm && allowed(state) != pending_) screen_ = Screen::Status;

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

    // Ett nytt fel visas även om skärmen är släckt.
    if (state == Heater::Fault && previous_ != Heater::Fault) {
        show(Message::Fault);
        lastPress_ = now;
    }
    previous_ = state;

    if (screen_ != Screen::Waiting && screen_ != Screen::Asleep && now - lastPress_ >= SleepMs)
        screen_ = Screen::Asleep;
}

Request Ui::takeRequest() {
    const Request request = request_;
    request_ = Request::None;
    return request;
}

} // namespace ui
