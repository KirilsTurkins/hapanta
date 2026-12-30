SELECT tenant,kind,proof FROM accounts WHERE id=?;
SELECT owner_id,agent,priority,title,phase,revision FROM tickets WHERE tenant=? AND id=?;
INSERT INTO tickets(tenant,id,owner_id,agent,priority,title,phase,revision) VALUES(?,?,?,?,?,?,?,?);
UPDATE tickets SET agent=?,phase=?,revision=? WHERE tenant=? AND id=? AND revision=?;
INSERT INTO events(tenant,op,ticket,actor,phase,revision) VALUES(?,?,?,?,?,?);
SELECT COUNT(CASE WHEN phase='claimed' THEN 1 END),COUNT(CASE WHEN phase='open' THEN 1 END),COUNT(CASE WHEN phase='resolved' THEN 1 END) FROM tickets WHERE tenant=?;
