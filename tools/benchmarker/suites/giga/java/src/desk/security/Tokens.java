package desk.security;

import desk.domain.Failure;
import desk.domain.Identity;
import java.security.GeneralSecurityException;
import java.security.MessageDigest;
import java.util.Base64;
import java.util.regex.Pattern;
import javax.crypto.Mac;
import static desk.codec.Json.ID;
import static desk.codec.Json.number;
import static desk.domain.Failure.Reason.UNAUTHENTICATED;
import static java.nio.charset.StandardCharsets.US_ASCII;

public final class Tokens {
    private static final long NOW = 1700000000;
    private static final Base64.Encoder ENCODE = Base64.getUrlEncoder().withoutPadding();
    private static final String HEADER = encode("{\"alg\":\"HS256\",\"typ\":\"JWT\"}") + ".";
    private static final Pattern CLAIMS = Pattern.compile(
            "\\{\"aud\":\"giga\",\"exp\":([0-9]{10}),\"iat\":([0-9]{10}),\"iss\":\"desk\"," +
            "\"role\":\"(member|agent)\",\"sub\":\"" + ID + "\",\"tenant\":" + ID + "\\}");
    private final Mac signing;

    public Tokens(String key) throws GeneralSecurityException {
        this.signing = Credentials.mac(key);
    }

    private static String encode(String data) { return ENCODE.encodeToString(data.getBytes(US_ASCII)); }

    // The JDK Mac instance has mutable state. Protect only the signing call.
    private synchronized String signature(String input) {
        return ENCODE.encodeToString(signing.doFinal(input.getBytes(US_ASCII)));
    }

    public String issue(Identity account) {
        String payload = "{\"aud\":\"giga\",\"exp\":" + (NOW + 3600) + ",\"iat\":" + NOW +
                ",\"iss\":\"desk\",\"role\":\"" + account.role() + "\",\"sub\":\"" + account.id() +
                "\",\"tenant\":" + account.tenant() + "}";
        String input = HEADER + encode(payload);
        return input + "." + signature(input);
    }

    public Identity verify(String authorization) {
        if (!authorization.startsWith("Bearer " + HEADER)) throw new Failure(UNAUTHENTICATED);
        String token = authorization.substring(7);
        int dot = token.indexOf('.', HEADER.length());
        if (dot <= HEADER.length() || token.length() - dot != 44) throw new Failure(UNAUTHENTICATED);
        String expected = signature(token.substring(0, dot));
        if (!MessageDigest.isEqual(expected.getBytes(US_ASCII), token.substring(dot + 1).getBytes(US_ASCII)))
            throw new Failure(UNAUTHENTICATED);

        String segment = token.substring(HEADER.length(), dot);
        byte[] bytes;
        try {
            bytes = Base64.getUrlDecoder().decode(segment);
        } catch (IllegalArgumentException ex) {
            throw new Failure(UNAUTHENTICATED);
        }
        if (!segment.equals(ENCODE.encodeToString(bytes))) throw new Failure(UNAUTHENTICATED);
        var m = CLAIMS.matcher(new String(bytes, US_ASCII));
        if (!m.matches()) throw new Failure(UNAUTHENTICATED);
        long exp = Long.parseLong(m.group(1)), iat = Long.parseLong(m.group(2));
        if (iat > NOW || NOW >= exp || exp - iat != 3600) throw new Failure(UNAUTHENTICATED);
        return new Identity(number(m, 4), number(m, 5), m.group(3));
    }
}
