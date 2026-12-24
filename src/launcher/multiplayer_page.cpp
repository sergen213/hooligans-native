#include <QCoreApplication>
#include <QFormLayout>
#include <arpa/inet.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <strings.h>
#include "launcher/pages.h"

namespace fs = std::filesystem;
namespace hgn::launcher {
namespace {
struct M { Q_DECLARE_TR_FUNCTIONS(MultiplayerPage) };

// XIIIConnection.dll: a host answers on the first free UDP port of these. A match itself runs over TCP, and there the
// computer that joins listens, on any free port, and the host connects to it.
constexpr int kFirstPort = 13013, kLastPort = 13031;

// IPv4 only: the original network code knows nothing else.
QStringList local_addresses() {
    QStringList out;
    ifaddrs* all = nullptr;
    if (getifaddrs(&all) != 0) return out;
    for (const auto* i = all; i; i = i->ifa_next) {
        if (!i->ifa_addr || i->ifa_addr->sa_family != AF_INET || !(i->ifa_flags & IFF_UP) || i->ifa_flags & IFF_LOOPBACK) continue;
        char text[INET_ADDRSTRLEN];
        if (inet_ntop(AF_INET, &reinterpret_cast<const sockaddr_in*>(i->ifa_addr)->sin_addr, text, sizeof text)) out << QString("%1 (%2)").arg(text, i->ifa_name);
    }
    freeifaddrs(all);
    return out;
}

int installed_maps(const fs::path& game_dir) {
    int count = 0;
    if (game_dir.empty()) return 0;
    const auto folder = resolve_nocase(game_dir, "MPlevels");
    if (!folder) return 0;
    std::error_code ec;
    for (fs::directory_iterator it(*folder, ec), end; !ec && it != end; it.increment(ec)) count += strcasecmp(it->path().extension().c_str(), ".x13") == 0;
    return count;
}
} // namespace

QWidget* make_multiplayer_page(Context& context) {
    auto* page = new Page(M::tr("Multiplayer"), M::tr("The game connects computers on a local network. There is no internet lobby."));
    auto* status = new Banner;
    status->show_message(Tone::Warn, M::tr("Only partly tested"), M::tr("Tested: two games on one computer, in the mode Last Man. Not tested: two real computers, three or four players, the other modes, and a match against the original game on Windows."));
    page->body->addWidget(status);

    const auto facts = [&](const QString& title) {
        auto* card = new Card(title);
        auto* form = new QFormLayout;
        form->setHorizontalSpacing(24);
        form->setVerticalSpacing(8);
        form->setRowWrapPolicy(QFormLayout::WrapLongRows);
        card->body->addLayout(form);
        page->body->addWidget(card);
        return [form](const QString& name, const QString& value) {
            auto* text = text_label(value);
            text->setTextInteractionFlags(Qt::TextSelectableByMouse);
            form->addRow(text_label(name, "muted"), text);
            return text;
        };
    };
    const auto game = facts(M::tr("In the game"));
    game(M::tr("Players"), M::tr("2 to 4, each on their own computer"));
    auto* maps = game(M::tr("Maps"), {});
    maps->setObjectName("maps");
    game(M::tr("Modes"), M::tr("Last Man, Strategic, The Cup, Drink It"));
    game(M::tr("Host a match"), M::tr("Create a match in the multiplayer menu, choose map and mode, wait for the others and start."));
    game(M::tr("Join a match"), M::tr("Let the game search the local network, or add the address of the host by hand."));
    game(M::tr("Leave a match"), M::tr("With Escape. A player who disappears without leaving stops the match for the others, as in the original."));
    game(M::tr("Name and club"), M::tr("Those of your player profile in the game."));

    const auto here = facts(M::tr("This computer"));
    auto* address = here(M::tr("Address"), {});
    address->setObjectName("addresses");
    here(M::tr("Firewall when you host"), M::tr("Allow incoming UDP, ports %1 to %2.").arg(kFirstPort).arg(kLastPort));
    here(M::tr("Firewall when you join"), M::tr("Allow incoming TCP from the computer of the host. The port is a different one every time."));

    const auto refresh = [&context, maps, address] {
        const int count = installed_maps(context.settings.get().game_dir);
        maps->setText(count ? M::tr("%n installed", nullptr, count) : M::tr("None installed"));
        const auto addresses = local_addresses();
        address->setText(addresses.isEmpty() ? M::tr("Not connected to a network") : addresses.join('\n'));
    };
    QObject::connect(&context, &Context::installation_changed, page, refresh);
    refresh();
    return page;
}
} // namespace hgn::launcher
