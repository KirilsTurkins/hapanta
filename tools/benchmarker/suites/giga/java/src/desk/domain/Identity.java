package desk.domain;

public record Identity(int id, int tenant, String role) {
    public boolean canRead(int owner) {
        return role.equals("agent") || owner == id;
    }
}
