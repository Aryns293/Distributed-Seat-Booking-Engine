-- scripts/redis/token_bucket.lua
-- Atomic token bucket rate limiter script.
--
-- KEYS[1]: The rate limit key for a specific client (e.g. "rl:client:123")
-- ARGV[1]: Bucket capacity (maximum tokens allowed, e.g., 10)
-- ARGV[2]: Refill rate per second (e.g., 2.5 tokens/sec)
-- ARGV[3]: Current timestamp in seconds (float, provided by caller to avoid Redis clock variation across instances)
-- ARGV[4]: Tokens requested (typically 1)
--
-- Returns: { 1/0 (allowed/denied), remaining_tokens (string) }
-- Note: remaining_tokens is returned as a string because it might be a fractional float.

local key = KEYS[1]
local capacity = tonumber(ARGV[1])
local refillRate = tonumber(ARGV[2])
local now = tonumber(ARGV[3])
local requested = tonumber(ARGV[4])

-- Retrieve current state from Redis Hash
local state = redis.call('HMGET', key, 'tokens', 'last_refill')
local tokens = tonumber(state[1])
local last_refill = tonumber(state[2])

if not tokens or not last_refill then
    -- Key doesn't exist; bucket is full
    tokens = capacity
    last_refill = now
else
    -- Bucket exists; calculate refill amount based on elapsed time
    local elapsed = now - last_refill
    if elapsed > 0 then
        local new_tokens = elapsed * refillRate
        tokens = math.min(capacity, tokens + new_tokens)
        last_refill = now -- only advance time if elapsed is positive
    end
end

local allowed = 0
if tokens >= requested then
    tokens = tokens - requested
    allowed = 1
end

-- Persist updated state
redis.call('HMSET', key, 'tokens', tostring(tokens), 'last_refill', tostring(last_refill))

-- Set key expiration to avoid lingering memory for inactive clients.
-- Expiration is roughly double the time needed to fully refill an empty bucket.
local expireTime = 3600
if refillRate > 0 then
    expireTime = math.ceil(capacity / refillRate) * 2
end
if expireTime < 1 then expireTime = 1 end
redis.call('EXPIRE', key, expireTime)

return { allowed, tostring(tokens) }
