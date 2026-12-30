package desk.security;

import java.security.GeneralSecurityException;
import java.security.MessageDigest;
import java.util.HexFormat;
import javax.crypto.Mac;
import javax.crypto.spec.SecretKeySpec;
import static java.nio.charset.StandardCharsets.US_ASCII;

public final class Credentials {
    private final Mac login;

    public Credentials(String key) throws GeneralSecurityException {
        this.login = mac(key);
    }

    static Mac mac(String key) throws GeneralSecurityException {
        Mac mac = Mac.getInstance("HmacSHA256");
        mac.init(new SecretKeySpec(key.getBytes(US_ASCII), "HmacSHA256"));
        return mac;
    }

    public boolean matches(String key, String stored) {
        String proof = HexFormat.of().formatHex(login.doFinal(key.getBytes(US_ASCII)));
        return MessageDigest.isEqual(proof.getBytes(US_ASCII), stored.getBytes(US_ASCII));
    }
}
