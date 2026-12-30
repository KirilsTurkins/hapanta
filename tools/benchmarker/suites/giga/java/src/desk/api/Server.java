package desk.api;

import desk.controller.Request;
import desk.controller.Response;
import desk.controller.TicketController;
import desk.controller.WatchController;
import com.sun.net.httpserver.HttpExchange;
import com.sun.net.httpserver.HttpHandler;
import com.sun.net.httpserver.HttpServer;
import java.io.IOException;
import java.net.InetSocketAddress;
import java.util.concurrent.ConcurrentHashMap;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.Executors;
import desk.security.Tokens;
import static java.nio.charset.StandardCharsets.US_ASCII;

public final class Server implements HttpHandler {
    private final TicketController tickets;
    private final Tokens tokens;
    private final int watchLimit;
    private final CountDownLatch stopped = new CountDownLatch(2);
    private final ConcurrentHashMap<InetSocketAddress, WatchController> watches = new ConcurrentHashMap<>();

    public Server(TicketController tickets, Tokens tokens, int watchLimit) {
        this.tickets = tickets;
        this.tokens = tokens;
        this.watchLimit = watchLimit;
    }

    public void serve() throws IOException, InterruptedException {
        System.setProperty("sun.net.httpserver.nodelay", "true");
        System.setProperty("sun.net.httpserver.idleInterval", "3600");
        System.setProperty("sun.net.httpserver.maxReqHeaderSize", "8192");
        var server = HttpServer.create(new InetSocketAddress("127.0.0.1", 0), 2);
        var handlers = Executors.newFixedThreadPool(2);
        server.createContext("/", this);
        server.setExecutor(handlers);
        server.start();
        try {
            System.err.println("READY " + server.getAddress().getPort());
            stopped.await();
        } finally {
            server.stop(0);
            handlers.shutdown();
        }
    }

    private static String header(HttpExchange exchange, String name) {
        String value = exchange.getRequestHeaders().getFirst(name);
        return value == null ? "" : value;
    }

    @Override public void handle(HttpExchange exchange) throws IOException {
        boolean close = "close".equalsIgnoreCase(header(exchange, "Connection"));
        var peerAddress = exchange.getRemoteAddress();
        try (exchange) {
            var headers = exchange.getRequestHeaders();
            if (!"HTTP/1.1".equals(exchange.getProtocol()) || !header(exchange, "Host").equals("desk.test") ||
                    !headers.containsKey("Content-Length") || headers.get("Content-Length").size() != 1)
                throw new IOException("invalid HTTP framing");
            int length = Integer.parseInt(header(exchange, "Content-Length"));
            if (length < 0 || length > 4096) throw new IOException("body size");
            byte[] data = exchange.getRequestBody().readNBytes(length);
            if (data.length != length) throw new IOException("incomplete body");

            var request = new Request(exchange.getRequestMethod(), exchange.getRequestURI().getRawPath(),
                    header(exchange, "Authorization"), header(exchange, "Content-Type"), new String(data, US_ASCII));
            String accept = header(exchange, "Accept");
            String media = accept.equals(Request.XML) ? Request.XML : Request.JSON;
            Response res = switch (accept) {
                case "", "*/*", Request.JSON, Request.XML -> request.path().startsWith("/v1/watches/")
                        ? watches.computeIfAbsent(peerAddress, peer -> new WatchController(tokens, watchLimit))
                                .handle(request)
                        : tickets.handle(request);
                default -> Response.unacceptable();
            };
            exchange.getResponseHeaders().set("Content-Type", media);
            if (res.code() == 401)
                exchange.getResponseHeaders().set("WWW-Authenticate", "Bearer realm=\"desk\"");
            byte[] bytes = res.encode(media).getBytes(US_ASCII);
            exchange.sendResponseHeaders(res.code(), bytes.length);
            exchange.getResponseBody().write(bytes);
        } finally {
            if (close) {
                watches.remove(peerAddress);
                stopped.countDown();
            }
        }
    }
}
