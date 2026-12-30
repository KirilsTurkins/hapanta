package desk.codec;

import desk.domain.Failure;
import java.io.StringReader;
import java.util.List;
import javax.xml.stream.XMLInputFactory;
import javax.xml.stream.XMLStreamConstants;
import javax.xml.stream.XMLStreamException;
import static desk.domain.Failure.Reason.INVALID_BODY;

public final class Xml {
    private Xml() {}

    // Each HTTP worker owns a streaming reader factory for the restricted profile.
    private static final ThreadLocal<XMLInputFactory> READERS = ThreadLocal.withInitial(() -> {
        var factory = XMLInputFactory.newDefaultFactory();
        factory.setProperty(XMLInputFactory.SUPPORT_DTD, false);
        factory.setProperty(XMLInputFactory.IS_SUPPORTING_EXTERNAL_ENTITIES, false);
        return factory;
    });

    public static String element(String name, String value) {
        return "<" + name + ">" + value + "</" + name + ">";
    }

    public static String[] read(String body, List<String> names) {
        if (!body.startsWith("<request>") || body.contains("<!") || body.contains("<?") || body.contains("&"))
            throw new Failure(INVALID_BODY);
        try {
            var reader = READERS.get().createXMLStreamReader(new StringReader(body));
            try {
                reader.nextTag();
                var values = new String[names.size()];
                var canonical = new StringBuilder("<request>");
                for (int i = 0; i < values.length; i++) {
                    if (reader.next() != XMLStreamConstants.START_ELEMENT || !reader.getLocalName().equals(names.get(i)))
                        throw new Failure(INVALID_BODY);
                    values[i] = reader.getElementText();
                    canonical.append(element(names.get(i), values[i]));
                }
                if (!body.contentEquals(canonical.append("</request>"))) throw new Failure(INVALID_BODY);
                return values;
            } finally {
                reader.close();
            }
        } catch (XMLStreamException e) {
            throw new Failure(INVALID_BODY);
        }
    }
}
