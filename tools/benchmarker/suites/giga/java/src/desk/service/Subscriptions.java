package desk.service;

import desk.domain.Failure;
import desk.domain.Identity;
import desk.domain.watches.Filter;
import desk.domain.watches.Watch;
import java.util.HashMap;
import java.util.List;
import java.util.Map;
import static desk.domain.Failure.Reason.*;

// Each connection owns this set of transient filters. No SQL runs here.
public final class Subscriptions {
    private record Key(int tenant, int owner, int id) {
        Key(Identity user, int id) { this(user.tenant(), user.id(), id); }
        boolean belongsTo(Identity user) { return tenant == user.tenant() && owner == user.id(); }
    }

    private final Map<Key, Watch> rules = new HashMap<>();
    private final int limit;

    public Subscriptions(int limit) { this.limit = limit; }

    public boolean put(Identity user, Watch watch) {
        var key = new Key(user, watch.id());
        if (rules.size() >= limit && !rules.containsKey(key)) throw new Failure(WATCH_LIMIT);
        return rules.put(key, watch) == null;
    }

    public Watch fetch(Identity user, int id, boolean remove) {
        var key = new Key(user, id);
        var found = remove ? rules.remove(key) : rules.get(key);
        if (found == null) throw new Failure(NOT_FOUND);
        return found;
    }

    public List<Integer> match(Identity user, Filter event) {
        return rules.entrySet().stream()
                .filter(row -> row.getKey().belongsTo(user) && row.getValue().matches(event))
                .map(row -> row.getValue().id()).sorted().toList();
    }
}
