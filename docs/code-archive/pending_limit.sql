-- Limit only pending records, not total database size.
-- Reject new pending records; never silently delete old measurements.
CREATE TRIGGER measurements_pending_limit
BEFORE INSERT ON measurements
WHEN NEW.delivery_state = 'pending'
 AND (SELECT COUNT(*) FROM measurements WHERE delivery_state = 'pending') >= 1000
BEGIN
    SELECT RAISE(ABORT, 'pending queue full (limit=1000)');
END;
