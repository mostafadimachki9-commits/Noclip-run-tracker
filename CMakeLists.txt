- name: Build the mod
        id: build
        uses: geode-sdk/build-geode-mod@main
        env:
          GITHUB_TOKEN: ${{ secrets.GITHUB_TOKEN }}
        with:
          target: iOS
          sdk: latest
