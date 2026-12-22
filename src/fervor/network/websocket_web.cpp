#include "../internal.h"

#include "network.h"

#ifdef LOVE_EMSCRIPTEN

#include <emscripten/websocket.h>

namespace fervor
{
namespace network
{

namespace
{

// Unreliable packets are dropped while more than this is waiting to be sent.
constexpr size_t MAX_UNRELIABLE_QUEUE = 64 * 1024;

// Uses the WebSockets of the browser.
class BrowserWebSocket : public Transport
{
public:
	BrowserWebSocket(const std::string &url)
		: url(url)
	{
		EmscriptenWebSocketCreateAttributes attributes;
		emscripten_websocket_init_create_attributes(&attributes);
		attributes.url = this->url.c_str();
		attributes.createOnMainThread = true;
		socket = 0;
		try
		{
			socket = emscripten_websocket_new(&attributes);
		}
		catch (...)
		{
			// The browser throws a JavaScript exception, for example if an encrypted
			// page uses an address that is not encrypted.
		}
		if (socket <= 0)
			throw love::Exception("The browser does not allow connecting to %s", url.c_str());
		emscripten_websocket_set_onopen_callback(socket, this, onOpen);
		emscripten_websocket_set_onmessage_callback(socket, this, onMessage);
		emscripten_websocket_set_onclose_callback(socket, this, onClose);
	}

	~BrowserWebSocket()
	{
		emscripten_websocket_close(socket, 1000, nullptr);
		emscripten_websocket_delete(socket);
	}

	void update(Handler &handler) override
	{
		if (closed)
			return;
		if (opened && !std::exchange(connected, true))
			handler.connected(ID, url);
		std::vector<Message> received;
		received.swap(packets);
		for (const Message &packet : received)
			handler.received(ID, packet.data(), packet.size());
		if (ended)
		{
			closed = true;
			handler.disconnected(ID, connected ? "The connection was closed." : "Could not connect to the server.");
		}
	}

	void send(ConnectionId, const void *data, size_t size, Delivery delivery, int) override
	{
		if (!opened || ended || closed)
			return;
		size_t waiting = 0;
		emscripten_websocket_get_buffered_amount(socket, &waiting);
		if (delivery == Delivery::Unreliable && waiting > MAX_UNRELIABLE_QUEUE)
			return;
		emscripten_websocket_send_binary(socket, const_cast<void *>(data), (uint32_t) size);
	}

	void close(ConnectionId) override
	{
		closed = true;
		emscripten_websocket_close(socket, 1000, nullptr);
	}

private:
	static constexpr ConnectionId ID = 1;

	static bool onOpen(int, const EmscriptenWebSocketOpenEvent *, void *data)
	{
		static_cast<BrowserWebSocket *>(data)->opened = true;
		return true;
	}

	static bool onMessage(int, const EmscriptenWebSocketMessageEvent *event, void *data)
	{
		auto self = static_cast<BrowserWebSocket *>(data);
		if (!event->isText && !self->closed)
			self->packets.emplace_back(event->data, event->data + event->numBytes);
		return true;
	}

	static bool onClose(int, const EmscriptenWebSocketCloseEvent *, void *data)
	{
		static_cast<BrowserWebSocket *>(data)->ended = true;
		return true;
	}

	std::string url;
	EMSCRIPTEN_WEBSOCKET_T socket;
	std::vector<Message> packets;
	bool opened = false, connected = false, ended = false, closed = false;
};

}

TransportFactory getWebSocketTransport()
{
	return {nullptr, [](const std::string &address, const TransportSettings &) { return std::make_unique<BrowserWebSocket>("ws://" + address); }};
}

TransportFactory getSecureWebSocketTransport()
{
	return {nullptr, [](const std::string &address, const TransportSettings &) { return std::make_unique<BrowserWebSocket>("wss://" + address); }};
}

}
}

#endif
