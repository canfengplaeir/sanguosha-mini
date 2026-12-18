## 动机 / 关联 Issue

<!-- 这个 PR 解决什么问题？Closes #123 / Refs #456 -->

## 改动说明

<!-- 做了什么、为什么这样做；规则类改动请附官方 FAQ / 规则依据 -->

- 

## 影响面

- [ ] 规则内核（结算/技能/牌堆）
- [ ] AI
- [ ] 快照/恢复或自检系统
- [ ] 控制台交互
- [ ] 构建 / CI / 文档

## 验证

<!-- 粘贴实际执行过的命令与结果 -->

```bash
make test
# 或
ctest --test-dir build --output-on-failure
```

- [ ] `smoke_test` 通过
- [ ] `sgs_selftest --verify` 通过
- [ ] 新增/修改了对应测试或自检场景
- [ ] 规则改动已核对官方 FAQ / 规则集
- [ ] 快照相关改动已更新 `SGS_SNAPSHOT` 版本与 round-trip 测试（如适用）
- [ ] 已递增 `VERSION` 并在 `README.md`「更新日志」添加对应 `### vX.Y.Z（日期）` 条目
