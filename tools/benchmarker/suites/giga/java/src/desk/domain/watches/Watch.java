package desk.domain.watches;

public record Watch(int id, Filter filter) {
    public boolean matches(Filter event) { return filter.accepts(event); }
}
