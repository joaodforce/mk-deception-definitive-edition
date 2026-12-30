# Playing online

MK ONLINE in the main menu lets two players fight, or play Chess Kombat or Puzzle Kombat. Up to eight can race in Motor Kombat. The devices connect to each other without a server.

All players need the same version of the port, made from the same discs. Only play with people you trust: the other players learn your internet address, and there is no anti-cheat.

## On the same network

One player hosts, and the match appears in the other player's list.

## Over the internet

The host sends the invite from the game to the other player. The other player copies it and chooses JOIN WITH INVITE. The host's router has to let the game in, and the game asks it to. If the host's screen says that this failed, use one of the ways below.

### Tailscale

You need a free [Tailscale](https://tailscale.com) account, and both players have to be on the same Tailscale network.

- **Mac and Windows:** choose TAILSCALE SIGN IN in the game. You don't need to install Tailscale. If no page opens in your browser, choose TAILSCALE SIGN IN again. It copies the address of the page, and you can paste it into any browser.
- **iPhone:** install the Tailscale app and turn it on. This also works on mobile data.

The match then appears in the other player's list, as on the same network. At least one of the two has to be signed in inside the game, on a Mac or Windows. The invite works over Tailscale too.

### TRY WITHOUT ROUTER

This needs no account and no change to the router. It depends on both networks and often fails on mobile data.

1. The host chooses TRY WITHOUT ROUTER and sends the new invite.
2. The other player copies it and chooses JOIN WITH INVITE. The game copies a reply.
3. The other player sends the reply to the host and keeps the game open.
4. The host copies the reply and chooses PASTE REPLY. Both games then try to connect for 30 seconds.

### Your router

Forward UDP port 26004 to the host's device.

[How online play works](DECISIONS.md#playing-online).
