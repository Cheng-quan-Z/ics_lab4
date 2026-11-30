/*
 * solver.c - Starter for Cache Lab Bonus.
 * solve() is called once per mystery cache. See solver.h and README.md.
 */


/* 思路：
1. b：读 0 后依次读 1, 2, 4, ...，第一个 miss 的偏移就是块大小 2^b。
2. E：用很大的步长 (2^(b+9)) 访问，所有地址都落到同一组；
  能"装下且回读全命中"的最多地址数就是 E。
3. s：步长 2^k 时，若 k < b+s，地址会分散到多个组，能装下 E+1 个；
  第一个装不下 E+1 个的 k 满足 k = b+s。
4. write_allocate：清空后先写 X，再读 X，命中说明写缺失时调入了块。
5. 替换策略：填满一组 0..E-1，再访问 0，再调入新块 E。
  LRU 换出 1，FIFO 换出 0；多轮重复，结果不稳定说明是 RANDOM。
*/
#include "solver.h"

#define MAX_E 16
#define ROUNDS 64

// 地址 i*stride，从 0 开始
static uint32_t addr_of(int i, uint32_t stride)
{
    return (uint32_t)i * stride;
}

// 以 stride 为步长读 n 个不同块，再全部回读一遍；全部命中返回 1
static int fits(uint32_t stride, int n)
{
    int i;
    cache_flush();
    for (i = 0; i < n; i++)
        cache_load(addr_of(i, stride));
    for (i = 0; i < n; i++)
        if (!cache_load(addr_of(i, stride)))
            return 0;
    return 1;
}

void solve(void)
{
    int b = 0, s, E, k, n, j, r;
    int policy = POLICY_LRU, write_allocate;
    uint32_t same_set;

    // 1. 块偏移位数 b
    cache_flush();
    cache_load(0);
    while (b < 31 && cache_load(1u << b))
        b++;

    // 2. 相联度 E：步长 2^(b+9) >= 2^(b+s)，所有地址同组
    same_set = 1u << (b + 9);
    E = 1;
    for (n = 2; n <= MAX_E + 1; n++) {
        if (!fits(same_set, n))
            break;
        E = n;
    }

    // 3. 组索引位数 s：找第一个装不下 E+1 个块的步长 2^k
    s = 9;
    for (k = b + 1; k <= b + 9; k++) {
        if (!fits(1u << k, E + 1)) {
            s = k - b;
            break;
        }
    }
    same_set = 1u << (b + s);

    // 4. 写分配：清空后写 X 再读 X
    cache_flush();
    cache_store(0);
    write_allocate = cache_load(0);

    // 5. 替换策略（E = 1 时不评分）
    if (E > 1) {
        int lru_like = 1, fifo_like = 1;
        for (r = 0; r < ROUNDS && (lru_like || fifo_like); r++) {
            for (j = 0; j < E; j++) {
                int hit;
                cache_flush();
                for (n = 0; n < E; n++){          
                    // 填满一组：块 0..E-1
                    cache_load(addr_of(n, same_set));
                }
                cache_load(addr_of(0, same_set)); // 命中块 0
                cache_load(addr_of(E, same_set)); // 调入新块，触发替换
                hit = cache_load(addr_of(j, same_set)); // 检查块 j 是否还在

                // LRU：只有块 1 被换出；FIFO：只有块 0 被换出
                if (hit != (j != 1))
                    lru_like = 0;
                if (hit != (j != 0))
                    fifo_like = 0;
            }
        }
        if (lru_like)
            policy = POLICY_LRU;
        else if (fifo_like)
            policy = POLICY_FIFO;
        else
            policy = POLICY_RANDOM;
    }

    report(b, s, E, policy, write_allocate);
}