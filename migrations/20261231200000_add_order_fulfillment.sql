-- The statuses follow the fulfillment of an order. 'Returned' and 'Cancelled' stay for the orders that have them.
CREATE TYPE order_status AS ENUM ('Confirmed', 'Crating', 'Transit', 'Delivered', 'Refunded', 'Returned', 'Cancelled');

ALTER TABLE "order"
    ALTER COLUMN status TYPE order_status USING (CASE status::text
        WHEN 'Ordered' THEN 'Confirmed'
        WHEN 'Processing' THEN 'Crating'
        WHEN 'Shipped' THEN 'Transit'
        WHEN 'Completed' THEN 'Delivered'
        ELSE status::text
    END)::order_status;

DROP TYPE order_status_type;

ALTER TYPE order_status RENAME TO order_status_type;

ALTER TABLE "order"
    ADD COLUMN tracking_carrier TEXT NOT NULL DEFAULT '',
    ADD COLUMN tracking_number  TEXT NOT NULL DEFAULT '',
    ADD COLUMN refunded_at      TIMESTAMP,
    ADD COLUMN refund_reference TEXT NOT NULL DEFAULT '',
    ADD COLUMN note             TEXT NOT NULL DEFAULT '',
    ADD COLUMN number           TEXT NOT NULL GENERATED ALWAYS AS
        ('FFA-' || CASE WHEN id < 100000 THEN lpad(id::text, 5, '0') ELSE id::text END) STORED;

-- Every write path goes through here, so no route can skip a stage.
CREATE FUNCTION check_order_status() RETURNS TRIGGER AS
$$
BEGIN
    IF NEW.status <> OLD.status AND NOT (
        NEW.status = 'Refunded'
        OR (OLD.status = 'Confirmed' AND NEW.status = 'Crating')
        OR (OLD.status = 'Crating' AND NEW.status = 'Transit')
        OR (OLD.status = 'Transit' AND NEW.status = 'Delivered')
    ) THEN
        RAISE EXCEPTION 'invalid_transition';
    END IF;

    -- Checked on shipping and when the tracking changes: orders shipped before had none.
    IF NEW.status = 'Transit'
        AND (OLD.status <> 'Transit' OR NEW.tracking_carrier <> OLD.tracking_carrier
            OR NEW.tracking_number <> OLD.tracking_number)
        AND (NEW.tracking_carrier = '' OR NEW.tracking_number = '') THEN
        RAISE EXCEPTION 'tracking_required';
    END IF;

    IF NEW.status = 'Refunded' AND OLD.status <> 'Refunded' THEN
        NEW.refunded_at = now();
    END IF;

    RETURN NEW;
END;
$$ LANGUAGE plpgsql;

CREATE TRIGGER check_order_status
    BEFORE UPDATE
    ON "order"
    FOR EACH ROW
EXECUTE PROCEDURE check_order_status();
