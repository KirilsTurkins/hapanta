package desk.domain.watches;

public record Filter(int priority, String state) {
    public boolean accepts(Filter event) {
        return state.equals(event.state) && priority <= event.priority;
    }
}
